#include "qinmo/net/ReactorTcpConnection.h"
#include "qinmo/net/EventLoop.h"
#include "qinmo/tool/Logger.h"

/// @namespace qinmo
namespace qinmo
{
/// @namespace qinmp::net
namespace net
{



// default event function
namespace detail
{
void defaultFuncConn(const RTcpConnPtr&) { }
void defaultFuncMessage(const RTcpConnPtr& conn, PacketBuffer& input, Timestamp)
{
    std::string str;
    input.retrieveAll(str);
    QINMO_INFO("Default Message fd = ", conn->getfd(), " receive: ", str);
}
void defaultFuncWater(const RTcpConnPtr&, std::size_t) { }
void defaultFuncClose() { }
} // namespace detail



ReactorTcpConnection::ReactorTcpConnection(EventLoop& loop, TcpConnect&& sock, const InetAddr& localAddr, const InetAddr& peerAddr, bool isKeepWriting)
    : loop_(loop)
    , sock_(std::move(sock))
    , channel_(loop, sock_.getfd())
    , localAddr_(localAddr)
    , peerAddr_(peerAddr)
    , connectFunc_(detail::defaultFuncConn)
    , disconnectFunc_(detail::defaultFuncConn)
    , messageFunc_(detail::defaultFuncMessage)
    , writeCompleteFunc_(detail::defaultFuncConn)
    , highWaterMarkFunc_(detail::defaultFuncWater)
    , closeFunc_(detail::defaultFuncClose)
    , peerShutdownFunc_(detail::defaultFuncConn)
    , state_(RTcpConnState::Connecting)
    , isPeerShutdown_(false)
    , isKeepWriting_(isKeepWriting)
    , waterMark_(64 * 1024)
    , inputBuffer_(0)
    , outputBuffer_(0)
{
    channel_.setReadEvent( [this](Timestamp time) -> void { handleRead(time); } );
    channel_.setWriteEvent( [this]() -> void { handleWrite(); } );
    channel_.setCloseEvent( [this]() -> void { handleClose(); } );
    channel_.setErrorEvent( [this]() -> void { handleError(); } );
    QINMO_INFO("new ReactorTcpConnection connect : fd=", sock_.getfd());

    if (!sock_.setKeepAlive(true))
        QINMO_WARN("ReactorTcpConnection:Create successful buf Failed to set keepAlive fd=", sock_.getfd());
}

ReactorTcpConnection::~ReactorTcpConnection()
{
    QINMO_TRACE("ReactorTcpConnection disconnect : fd=", sock_.getfd(), ", state=", getStateStr().data());

    for (const TimerID& id : timers_)
        loop_.timerCancel(id);
}


int ReactorTcpConnection::getfd() const noexcept
{
    return sock_.getfd();
}

bool ReactorTcpConnection::getIsConnect() const noexcept
{
    return state_ == RTcpConnState::Connected;
}

bool ReactorTcpConnection::getIsPeerShutdown() const noexcept
{
    return isPeerShutdown_;
}

EventLoop& ReactorTcpConnection::getLoop() noexcept
{
    return loop_;
}

const EventLoop& ReactorTcpConnection::getLoop() const noexcept
{
    return loop_;
}

InetAddr ReactorTcpConnection::getLocalAddr() const noexcept
{
    return localAddr_;
}

InetAddr ReactorTcpConnection::getPeerAddr() const noexcept
{
    return peerAddr_;
}


void ReactorTcpConnection::connectEstablished()
{
    QINMO_DEBUG("ReactorTcpConnection:enter fd=", sock_.getfd(), ", established.");
    state_ = RTcpConnState::Connected;
    channel_.tie(shared_from_this());
    channel_.enableRead();

    if (connectFunc_)
        connectFunc_(shared_from_this());
}

void ReactorTcpConnection::connectDestroyed()
{
    QINMO_DEBUG("ReactorTcpConnection:enter destroyed fd=", sock_.getfd(), ", state=", getStateStr().data());
    if (RTcpConnState::Connected == state_)
    {
        state_ = RTcpConnState::Disconnected;
        channel_.disableAll();

        if (disconnectFunc_)
            disconnectFunc_(shared_from_this());
    }

    channel_.remove();
}

TimerID ReactorTcpConnection::timerAt(Timestamp timestamp, TimerConnFunc func)
{
    return timerRepeatAt(timestamp, 0.0, std::move(func));
}

TimerID ReactorTcpConnection::timerAfter(double seconds, TimerConnFunc func)
{
    return timerRepeatAt(Timestamp::now() + static_cast<int64_t>(seconds * Timestamp::MicToSec), 0.0, std::move(func));
}

TimerID ReactorTcpConnection::timerRepeatAt(Timestamp timestamp, double intervalSeconds, TimerConnFunc func)
{
    if (!func)
    {
        QINMO_WARN("ReactorTcpConnection.timerRepeatAt: func cannot be nullptr. fd=", sock_.getfd());
        return TimerID();
    }

    std::weak_ptr<ReactorTcpConnection> weakPtr = shared_from_this();
    TimerID id = loop_.timerRepeatAt(
        timestamp,
        intervalSeconds,
        [weakPtr, func]() -> void
        {
            RTcpConnPtr p = weakPtr.lock();
            if (p)
                func(p);
        }
    );
    timers_.insert(id);
    return id;
}

TimerID ReactorTcpConnection::timerRepeatAfter(double beginSeconds, double intervalSeconds, TimerConnFunc func)
{
    return timerRepeatAt(Timestamp::now() + static_cast<int64_t>(beginSeconds * Timestamp::MicToSec), intervalSeconds, std::move(func));
}

void ReactorTcpConnection::timerCancel(TimerID id)
{
    timers_.erase(id);
    return loop_.timerCancel(id);
}


void ReactorTcpConnection::send(const std::string& str)
{
    QINMO_DEBUG("send in connection: ", str.size(), " byte.");
    if (loop_.isInCurrentThread())
    {
        sendInLoop(qinmo::StringView(str.data(), str.size()));
    }
    else
    {
        auto ptr = shared_from_this();
        loop_.runInLoop(
            [ptr, str]()
            {
                ptr->sendInLoop(qinmo::StringView(str.data(), str.size()));
            }
        );
    }
}

void ReactorTcpConnection::send(const PacketBuffer& buf)
{
    qinmo::StringView sv;
    buf.peekAll(sv);
    QINMO_DEBUG("send in connection: ", sv);
    if (loop_.isInCurrentThread())
    {
        sendInLoop(sv);
    }
    else
    {
        auto ptr = shared_from_this();
        std::string str(sv.data(), sv.size());
        loop_.runInLoop(
            [ptr, str]()
            {
                qinmo::StringView sv(str.data(), str.size());
                ptr->sendInLoop(sv);
            }
        );
    }
}

void ReactorTcpConnection::sendInLoop(qinmo::StringView sv)
{
    if (RTcpConnState::Connected != state_)
        return;

    std::size_t oldSize = outputBuffer_.getReadableSize();
    std::size_t currIndex = 0;

    // try writing directly when nothing in buffer
    if (!channel_.isWrite() && 0 == oldSize)
    {
        size_t len = detail::send(sock_.getfd(), sv.data(), sv.size());
        if (len >= 0)
        {
            if (len == sv.size() && writeCompleteFunc_)
            {
                RTcpConnPtr self = shared_from_this();
                loop_.queueInLoop(
                    [self]() -> void
                    {
                        self->writeCompleteFunc_(self);
                    }
                );
                return;
            }
            currIndex = len;
        }
        else
        {
            if (errno != EWOULDBLOCK)
            {
                QINMO_ERROR("ReactorTcpConnection:Failed to send string directly. fd=", sock_.getfd());
                if (errno == EPIPE || errno == ECONNRESET)
                    return;
            }
        }
    }

    // determine whether call highWaterMark
    std::size_t newSize = oldSize + sv.size() - currIndex;
    if (highWaterMarkFunc_ && waterMark_ > oldSize && waterMark_ <= newSize)
    {
        RTcpConnPtr self = shared_from_this();
        loop_.queueInLoop(
            [self, newSize]() -> void
            {
                self->highWaterMarkFunc_(self, newSize);
            }
        );
    }

    qinmo::StringView temp = sv.substr(currIndex, sv.size() - currIndex);
    outputBuffer_.appendString(std::string(temp.data(), temp.size()));

    if (!channel_.isWrite())
        channel_.enableWrite();
}



void ReactorTcpConnection::setTcpNoDelay(bool enable)
{
    RTcpConnPtr self = shared_from_this();
    loop_.runInLoop(
        [self, enable]() -> void
        {
            self->sock_.setTcpNoDelay(enable);
        }
    );
}

void ReactorTcpConnection::shutdown()
{
    RTcpConnPtr self = shared_from_this();
    loop_.runInLoop(
        [self]() -> void
        {
            if (RTcpConnState::Connected != self->state_ && RTcpConnState::Connecting != self->state_)
                return;

            self->state_ = RTcpConnState::Disconnecting;
            if (!self->channel_.isWrite())
            {
                QINMO_DEBUG("shutdown in shutdown.");
                self->sock_.shutdownWrite();
                if (self->isKeepWriting_ && self->isPeerShutdown_)
                    self->handleClose();
            }
        });
}

void ReactorTcpConnection::close()
{
    RTcpConnPtr self = shared_from_this();
    loop_.queueInLoop(
        [self]() -> void
        {
            if (RTcpConnState::Connecting == self->state_ || RTcpConnState::Disconnected == self->state_)
                return;

            self->handleClose();
        });
}


void ReactorTcpConnection::setConnectFunc(const ConnectFunc& f)
{
    connectFunc_ = f;
}

void ReactorTcpConnection::setDisconnectFunc(const DisconnectFunc& f)
{
    disconnectFunc_ = f;
}

void ReactorTcpConnection::setWriteCompleteFunc(const WriteCompleteFunc& f)
{
    writeCompleteFunc_ = f;
}

void ReactorTcpConnection::setMessageFunc(const MessageFunc& f)
{
    messageFunc_ = f;
}

void ReactorTcpConnection::setHighWaterMarkFunc(std::size_t waterMark, const HighWaterMarkFunc &f)
{
    waterMark_ = waterMark;
    highWaterMarkFunc_ = f;
}

void ReactorTcpConnection::setCloseFunc(const CloseFunc& f)
{
    closeFunc_ = f;
}

void ReactorTcpConnection::setPeerShutdownFunc(const PeerShutdownFunc& f)
{
    peerShutdownFunc_ = f;
}

qinmo::StringView ReactorTcpConnection::getStateStr() const
{
    switch (state_)
    {
    case RTcpConnState::Connected:
        return "Connected";
    case RTcpConnState::Connecting:
        return "Connecting";
    case RTcpConnState::Disconnecting:
        return "Disconnecting";
    case RTcpConnState::Disconnected:
        return "Disconnected";
    default:
        return "**ERROR**type";
    }
}

void ReactorTcpConnection::handleRead(Timestamp time)
{
    int save = 0;
    ssize_t len = inputBuffer_.readFd(sock_.getfd(), save);

    if (0 > len)
    {
        if (EAGAIN == errno || EWOULDBLOCK == errno || EINTR == errno)
            return;

        handleError();
    }
    else if (0 == len)
    {
        isPeerShutdown_ = true;
        if (peerShutdownFunc_)
            peerShutdownFunc_(shared_from_this());

        QINMO_DEBUG("isKeepWriting: ", isKeepWriting_);
        if (!isKeepWriting_)
            return handleClose();

        channel_.disableRead();

        if (RTcpConnState::Disconnecting == state_)
        {
            QINMO_DEBUG("shutdown in handleRead");
            return handleClose();
        }
    }
    else
    {
        if (messageFunc_)
            messageFunc_(shared_from_this(), inputBuffer_, time);
    }
}

void ReactorTcpConnection::handleWrite()
{
    // maybe close in handleRead
    if (!channel_.isWrite())
    {
        QINMO_WARN("ReactorTcpConnection fd=", sock_.getfd(), " is down, no more writing.");
        return;
    }

    int save = 0;
    outputBuffer_.writeFd(sock_.getfd(), save);
    if (save != 0)
    {
        if (EAGAIN != save && EWOULDBLOCK != save)
        {
            handleError();
            handleClose();
        }

        return;
    }

    if (0 != outputBuffer_.getReadableSize())
        return;

    channel_.disableWrite();
    if (writeCompleteFunc_)
    {
        RTcpConnPtr self = shared_from_this();
        loop_.queueInLoop([self]() -> void { self->writeCompleteFunc_(self); });
    }

    if (RTcpConnState::Disconnecting == state_)
    {
        QINMO_DEBUG("shutdown in writeComplete");
        sock_.shutdownWrite();
        if (isKeepWriting_ && isPeerShutdown_)
            handleClose();
    }
}

void ReactorTcpConnection::handleClose()
{
    if (RTcpConnState::Disconnected == state_)
        return;

    QINMO_INFO("ReactorTcpConnection close. fd=", sock_.getfd(), ", state=", getStateStr().data());
    state_ = RTcpConnState::Disconnected;
    channel_.disableAll();

    if (disconnectFunc_)
        disconnectFunc_(shared_from_this());

    closeFunc_();
}

void ReactorTcpConnection::handleError()
{
    int opt = 0;
    socklen_t optLen = sizeof(opt);
    if (detail::getSockOpt(sock_.getfd(), SOL_SOCKET, SO_ERROR, &opt, optLen) < 0)
        QINMO_ERROR("fd:", sock_.getfd(), " handleError, and getsockopt() error. errno code:", errno, ":", qinmo::detail::strerror(errno));
    else
    {
        if (ECONNRESET == opt || EPIPE == opt)
            QINMO_WARN("fd:", sock_.getfd(), " handleError. errno code:", opt, ":", qinmo::detail::strerror(opt));
        else
            QINMO_ERROR("fd:", sock_.getfd(), " handleError. errno code:", opt, ":", qinmo::detail::strerror(opt));
    }

    handleClose();
}

} // namespace net
} // namespace qinmo