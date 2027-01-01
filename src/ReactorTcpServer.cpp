#include "qinmo/net/ReactorTcpServer.h"
#include "qinmo/net/EventLoop.h"
#include "qinmo/tool/Logger.h"

/// @namespace qinmo
namespace qinmo
{
/// @namespace qinmp::net
namespace net
{

ReactorTcpServer::ReactorTcpServer(const InetAddr& listenAddr, unsigned int numThread, bool reusePort, bool isKeepWriting)
    : ReactorTcpServer(EventLoop::instance(), listenAddr, numThread, reusePort, isKeepWriting)
{ }

ReactorTcpServer::ReactorTcpServer(EventLoop& loop, const InetAddr& listenAddr, unsigned int numThread, bool reusePort, bool isKeepWriting)
    : loop_(loop)
    , threadPool_(new EventLoopThreadPool(loop, numThread))
    , connect_(detail::defaultFuncConn)
    , disconnect_(detail::defaultFuncConn)
    , message_(detail::defaultFuncMessage)
    , writeComplete_(detail::defaultFuncConn)
    , peerShutdown_(detail::defaultFuncConn)
    , sock_(TcpListen::createNonBlockOrDie(listenAddr))
    , acceptChannel_(loop, sock_.getfd())
    , started_(false)
    , isKeepWriting_(isKeepWriting)
    , numConn_(0)
{
    QINMO_INFO("ReactorTcpServer create.");
    if (!sock_.isValid())
    {
        QINMO_FATAL("Failed to create socket with nonblockOrDie.");
        std::exit(-1);
    }

    if (!sock_.setReuseAddr(true))
        QINMO_ERROR("Failed to set reuse address.");
    if (!sock_.setReusePort(reusePort))
        QINMO_WARN("Failed to set reuse port.");

    if (!sock_.bind(listenAddr))
    {
        QINMO_FATAL("Failed to bind.");
        std::exit(-1);
    }

    acceptChannel_.setReadEvent( [this](Timestamp stamp) -> void { newConnect(stamp); } );
    QINMO_DEBUG("TcpServer:listen socket create successful. fd=", sock_.getfd());
}

ReactorTcpServer::~ReactorTcpServer()
{
    QINMO_INFO("ReactorTcpServer quit.");
    acceptChannel_.disableAll();
    acceptChannel_.remove();
}


void ReactorTcpServer::setConnectFunc(const ConnectFunc& f)
{
    connect_ = f;
}

void ReactorTcpServer::setDisconnectFunc(const DisconnectFunc& f)
{
    disconnect_ = f;
}

void ReactorTcpServer::setMessageFunc(const MessageFunc& f)
{
    message_ = f;
}

void ReactorTcpServer::setWriteCompleteFunc(const WriteCompleteFunc& f)
{
    writeComplete_ = f;
}

void ReactorTcpServer::setPeerShutdownFunc(const PeerShutdownFunc& f)
{
    peerShutdown_ = f;
}


void ReactorTcpServer::start(EventLoopThread::EventLoopThreadInitFunc func)
{
    if (started_.load()) return;

    threadPool_->start(func);
    loop_.runInLoop(
        [this]()
        {
            QINMO_DEBUG("start listen.");
            if (sock_.isListen())
            {
                QINMO_WARN("Already in listen state.");
                return;
            }

            if (!sock_.listen())
            {
                QINMO_FATAL("Failed to listen.");
                std::exit(-1);
            }
            acceptChannel_.enableRead();
        }
    );
}

EventLoop& ReactorTcpServer::getLoop() noexcept
{
    return loop_;
}

const EventLoop& ReactorTcpServer::getLoop() const noexcept
{
    return loop_;
}


void ReactorTcpServer::newConnect(Timestamp time)
{
    InetAddr peerAddr;
    TcpConnect cli = sock_.acceptNonBlockOrDie(peerAddr);
    if (!cli.isValid())
    {
        QINMO_ERROR("Failed to accept - client invalid. cfd=", cli.getfd());
        return;
    }
    QINMO_TRACE("New client: ", numConn_.load(), ", fd: ", cli.getfd(), ", ip: ", peerAddr.getIP(), ", port: ", peerAddr.getPort(), ".");

    EventLoop& subLoop = threadPool_->getNextLoop();
    InetAddr localAddr = sock_.getLocalAddr();
    if (!localAddr.isValid())
        QINMO_ERROR("Falied to get TcpServer address. lfd=", sock_.getfd(), ", cfd=", cli.getfd());

    int tempfd = cli.getfd();
    RTcpConnPtr conn =
        std::make_shared<ReactorTcpConnection>(
            subLoop,
            std::move(cli),
            localAddr,
            peerAddr,
            isKeepWriting_
        );

    rConnects_[tempfd] = conn;
    conn->setConnectFunc(connect_);
    conn->setDisconnectFunc(disconnect_);
    conn->setMessageFunc(message_);
    conn->setWriteCompleteFunc(writeComplete_);
    conn->setPeerShutdownFunc(peerShutdown_);
    std::weak_ptr<ReactorTcpConnection> weakConn = conn;
    conn->setCloseFunc(
        [this, weakConn]() -> void
        {
            RTcpConnPtr conn = weakConn.lock();
            QINMO_DEBUG(conn.use_count());
            if (conn)
                removeConnect(conn);
        }
    );

    subLoop.runInLoop( [this, conn]() -> void { conn->connectEstablished(); } );
}

void ReactorTcpServer::removeConnect(const RTcpConnPtr& conn)
{
    QINMO_TRACE("ReactorTcpServer remove connection. cfd=", conn->getfd());

    conn->getLoop().queueInLoop(
        [this, conn]() -> void
        {
            rConnects_.erase(conn->getfd());
            conn->connectDestroyed();
        }
    );
}

} // namespace net
} // namespace qinmo