#include "qinmo/net/ReactorTcpClient.h"
#include "qinmo/net/EventLoop.h"
#include "qinmo/tool/Logger.h"

namespace qinmo::net
{

ReactorTcpClient::ReactorTcpClient(const InetAddr& serverAddr, bool isKeepWriting)
    : core_(std::make_shared<detail::ReactorTcpClientCore>(EventLoop::instance(), serverAddr, isKeepWriting))
{ }

ReactorTcpClient::ReactorTcpClient(EventLoop& loop, const InetAddr& serverAddr, bool isKeepWriting)
    : core_(std::make_shared<detail::ReactorTcpClientCore>(loop, serverAddr, isKeepWriting))
{ }

void ReactorTcpClient::connect()
{
    return core_->connect();
}

void ReactorTcpClient::disconnect()
{
    return core_->disconnect();
}

void ReactorTcpClient::stopConnecting()
{
    return core_->stopConnecting();
}



EventLoop& ReactorTcpClient::getLoop() noexcept
{
    return core_->getLoop();
}

const EventLoop& ReactorTcpClient::getLoop() const noexcept
{
    return core_->getLoop();
}

bool ReactorTcpClient::isConnect() const
{
    return core_->isConnect();
}

bool ReactorTcpClient::isRetry() const noexcept
{
    return core_->isRetry();
}

void ReactorTcpClient::setRetry(bool enable) noexcept
{
    return core_->setRetry(enable);
}



void ReactorTcpClient::setConnectFunc(const ConnectFunc& f)
{
    return core_->setConnectFunc(f);
}

void ReactorTcpClient::setDisconnectFunc(const DisconnectFunc& f)
{
    return core_->setDisconnectFunc(f);
}

void ReactorTcpClient::setMessageFunc(const MessageFunc& f)
{
    return core_->setMessageFunc(f);
}

void ReactorTcpClient::setWriteCompleteFunc(const WriteCompleteFunc& f)
{
    return core_->setWriteCompleteFunc(f);
}

void ReactorTcpClient::setPeerShutdownFunc(const PeerShutdownFunc& f)
{
    return core_->setPeerShutdownFunc(f);
}




namespace detail
{

ReactorTcpClientCore::ReactorTcpClientCore(EventLoop& loop, const InetAddr& serverAddr, bool isKeepWriting)
    : loop_(loop)
    , serverAddr_(serverAddr)
    , state_(ClientState::kDisconnect)
    , isRetry_(false)
    , needStart_(true)
    , connectFunc_(detail::defaultFuncConn)
    , disconnectFunc_(detail::defaultFuncConn)
    , messageFunc_(detail::defaultFuncMessage)
    , writeCompleteFunc_(detail::defaultFuncConn)
    , channel_(nullptr)
    , isKeepWriting_(isKeepWriting)
{
    QINMO_INFO("ReactorTcpClientCore create.");
}

ReactorTcpClientCore::~ReactorTcpClientCore()
{
    needStart_.store(false);
    RTcpConnPtr conn;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        conn = connection_;
        connection_.reset();
    }

    if (conn)
    {
        loop_.queueInLoop( [conn]() { conn->handleClose(); } );
    }
    else
    {
        if (ClientState::kConnecting == state_)
        {
            Channel* channelPtr = channel_.release();
            loop_.queueInLoop(
                [channelPtr]() -> void
                {
                    if (nullptr == channelPtr)
                        return;

                    channelPtr->disableAll();
                    channelPtr->remove();
                    delete channelPtr;
                }
            );
        }
    }
}



void ReactorTcpClientCore::connect() 
{
    QINMO_INFO("Client begin connecting. serverIP: ", serverAddr_.getIP());

    needStart_.store(true);
    std::shared_ptr<ReactorTcpClientCore> self = shared_from_this();
    loop_.runInLoop( [self]() { self->start(); } );
}

void ReactorTcpClientCore::disconnect()
{
    needStart_.store(false);
    RTcpConnPtr conn;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        conn = connection_;
    }

    if (conn)
        loop_.runInLoop( [conn]() -> void { conn->shutdown(); } );
    else
        stopConnecting();
}

void ReactorTcpClientCore::stopConnecting()
{
    needStart_.store(false);

    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (ClientState::kConnecting == state_)
        {
            state_ = ClientState::kDisconnect;
            removeChannel();
            sock_.close();
        }
    }
}



EventLoop& ReactorTcpClientCore::getLoop() noexcept
{
    return loop_;
}

const EventLoop& ReactorTcpClientCore::getLoop() const noexcept
{
    return loop_;
}

bool ReactorTcpClientCore::isConnect() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return nullptr != connection_;
}

bool ReactorTcpClientCore::isRetry() const noexcept
{
    return isRetry_.load();
}

void ReactorTcpClientCore::setRetry(bool enable) noexcept
{
    isRetry_.store(enable);
}



void ReactorTcpClientCore::setConnectFunc(const ConnectFunc& f)
{
    connectFunc_ = f;
}

void ReactorTcpClientCore::setDisconnectFunc(const DisconnectFunc& f)
{
    disconnectFunc_ = f;
}

void ReactorTcpClientCore::setMessageFunc(const MessageFunc& f)
{
    messageFunc_ = f;
}

void ReactorTcpClientCore::setWriteCompleteFunc(const WriteCompleteFunc& f)
{
    writeCompleteFunc_ = f;
}

void ReactorTcpClientCore::setPeerShutdownFunc(const PeerShutdownFunc& f)
{
    peerShutdownFunc_ = f;
}



void ReactorTcpClientCore::removeChannel()
{
    channel_->disableAll();
    channel_->remove();
    std::shared_ptr<ReactorTcpClientCore> self = shared_from_this();
    loop_.queueInLoop( [self]() -> void { self->channel_.reset(); } );
}

void ReactorTcpClientCore::start()
{
    if (!needStart_.load())
    {
        QINMO_DEBUG("Start condition is not met.");
        return;
    }

    sock_ = SocketTCP::createNonBlockOrDie(serverAddr_);
    int saveError = 0;
    if (!sock_.connect(serverAddr_))
        saveError = errno;

    switch(saveError)
    {
        case 0:
        case EINPROGRESS:
        case EINTR:
        case EISCONN:
        {
            state_ = ClientState::kConnecting;
            channel_.reset(new Channel(loop_, sock_.getfd()));
            std::weak_ptr<ReactorTcpClientCore> weakSelf = shared_from_this();
            channel_->setWriteEvent(
                [weakSelf]() -> void
                {
                    std::shared_ptr<ReactorTcpClientCore> self = weakSelf.lock();
                    if (self)
                        self->handleWrite();
                }
            );
            channel_->setErrorEvent(
                [weakSelf]() -> void
                {
                    std::shared_ptr<ReactorTcpClientCore> self = weakSelf.lock();
                    if (self)
                        self->handleError();
                }
            );
            channel_->enableWrite();
            break;
        }

        case EAGAIN:
        case EADDRINUSE:
        case EADDRNOTAVAIL:
        case ECONNREFUSED:
        case ENETUNREACH:
        {
            retry();
            break;
        }

        case EACCES:
        case EPERM:
        case EAFNOSUPPORT:
        case EALREADY:
        case EBADF:
        case EFAULT:
        case ENOTSOCK:
        {
            QINMO_ERROR("connect error.");
            sock_.close();
            break;
        }

        default:
        {
            QINMO_ERROR("Unexpected error.");
            sock_.close();
            break;
        }
    }
}

void ReactorTcpClientCore::retry()
{
    state_ = ClientState::kDisconnect;
    sock_.close();
    if (isRetry_ && needStart_)
    {
        QINMO_INFO("Retry to connect ", serverAddr_.getIP(), ":", serverAddr_.getPort(), " in ", retryMs_, " milliseconds.");
        std::weak_ptr<ReactorTcpClientCore> weakSelf = shared_from_this();
        loop_.timerAfter(
            retryMs_ / 1000,
            [weakSelf]() -> void
            {
                std::shared_ptr<ReactorTcpClientCore> self = weakSelf.lock();
                if (self)
                    self->start();
            }
        );
        retryMs_ = std::min(retryMs_ * 2, kMaxRetryMs);
    }
    else
    {
        QINMO_DEBUG("Do not call retry.");
    }
}

void ReactorTcpClientCore::newConnect()
{
    TcpConnect sock(std::move(sock_));
    if (!sock.isValid())
    {
        QINMO_ERROR("Failed to attach - connect invalid. cfd=", sock.getfd());
        return;
    }

    InetAddr local = sock.getLocalAddr();
    InetAddr peer = sock.getPeerAddr();
    if (!peer.isValid())
        QINMO_ERROR("Failed to get address. local: ip = ", local.getIP(), " port = ", local.getPort(), "; peer: ip = ", peer.getIP(), " port = ", peer.getPort());

    RTcpConnPtr conn =
        std::make_shared<ReactorTcpConnection>(
            loop_,
            std::move(sock),
            local,
            peer,
            isKeepWriting_
        );
    conn->setConnectFunc(connectFunc_);
    conn->setDisconnectFunc(disconnectFunc_);
    conn->setMessageFunc(messageFunc_);
    conn->setWriteCompleteFunc(writeCompleteFunc_);
    conn->setPeerShutdownFunc(peerShutdownFunc_);
    std::weak_ptr<ReactorTcpClientCore> weakSelf = shared_from_this();
    conn->setCloseFunc(
        [weakSelf]() -> void
        {
            std::shared_ptr<ReactorTcpClientCore> self = weakSelf.lock();
            QINMO_DEBUG(self.use_count());
            if (self)
                self->removeConnect();
        }
    );

    {
        std::lock_guard<std::mutex> lock(mutex_);
        connection_ = conn;
    }
    conn->connectEstablished();
}

void ReactorTcpClientCore::removeConnect()
{
    QINMO_INFO("Client connect being remove.");
    RTcpConnPtr conn;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        conn = connection_;
        connection_.reset();
    }

    loop_.queueInLoop( [conn]() -> void { conn->connectDestroyed(); } );
    if (isRetry() && needStart_.load())
    {
        QINMO_INFO("Reconnect to ", serverAddr_.getIP(), ':', serverAddr_.getPort(), '.');
        retryMs_ = kInitRetryMs;
        state_ = ClientState::kDisconnect;
        start();
    }
}



void ReactorTcpClientCore::handleWrite()
{
    // handleError has been called
    if (ClientState::kConnecting != state_)
        return;

    // Tcp connection established
    removeChannel();
    int error = detail::getSocketError(sock_.getfd());
    if (error)
    {
        QINMO_WARN("Connect error. fd = ", sock_.getfd(), " errorCode = ", error);
        retry();
        return;
    }
    else if (detail::isConnectSelf(sock_.getfd()))
    {
        QINMO_WARN("Connect connect-self. fd = ", sock_.getfd());
        retry();
        return;
    }

    if (!needStart_.load())
    {
        state_ = ClientState::kDisconnect;
        sock_.close();
    }
    else
    {
        state_ = ClientState::kConnected;
        newConnect();
    }
}

void ReactorTcpClientCore::handleError()
{
    QINMO_WARN("handleError has been called.");
    if (ClientState::kConnecting != state_)
    {
        QINMO_ERROR("???bug???Nonconnecting state in handleError. state=", (ClientState::kConnected == state_ ? "connected" : "disconnect"));
        return;
    }

    removeChannel();
    state_ = ClientState::kDisconnect;
    retry();
}
} // namespace detail
} // namespace qinmo::net
