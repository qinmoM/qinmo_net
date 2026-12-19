#include "qinmo/net/http/Server.h"
#include "qinmo/tool/Logger.h"

namespace qinmo::net::http
{

Server::Server(EventLoop* loop, const InetAddr& listenAddr, unsigned int numThread, bool isSaveBody, std::size_t waterMark, bool reusePort)
    : server_(loop, listenAddr, numThread, reusePort, true)
    , isSaveBody_(isSaveBody)
    , waterMark_(waterMark)
{
    server_.setConnectFunc(
        [this](const RTcpConnPtr& conn)
        {
            connect(conn);
        });
    server_.setDisconnectFunc(
        [this](const RTcpConnPtr& conn)
        {
            disconnect(conn);
        });
    server_.setMessageFunc(
        [this](const RTcpConnPtr& conn, PacketBuffer& buffer, Timestamp timestamp)
        {
            onMessage(conn, buffer, timestamp);
        });
}

Server::~Server() { }



void Server::start()
{
    QINMO_INFO("Http Server is starting."); 
    server_.start();
}

void Server::setHeadersFunc(RequestHeadersFunc func)
{
    headersFunc_ = std::move(func);
}

void Server::setMessageFunc(RequestMessageFunc func)
{
    messageFunc_ = std::move(func);
}

void Server::setCompleteFunc(RequestCompleteFunc func)
{
    completeFunc_ = std::move(func);
}

void Server::setResponseFunc(ResponseBodyFunc func)
{
    bodyFunc_ = std::move(func);
}



void Server::setConnectFunc(ConnectFunc func)
{
    connectFunc_ = std::move(func);
}

void Server::setDisconnectFunc(DisconnectFunc func)
{
    disconnectFunc_ = std::move(func);
}



void Server::handleConnect(const RTcpConnPtr& conn, Context& context)
{
    Context::ServerHandle handle = context.handle_;
    QINMO_DEBUG("handle connect 2. handleId=", static_cast<int>(handle));
    if (Context::ServerHandle::Reset == handle)
    {
        handle = Context::ServerHandle::Close;
        QINMO_FATAL("handle connect 2 do not accpet Reset");
    }

    if (Context::ServerHandle::Close == handle)
        conn->close();
    else if (Context::ServerHandle::Shutdown == handle)
        conn->shutdown();
}

void Server::handleConnect(const RTcpConnPtr& conn, Context& context, PacketBuffer& buffer)
{
    Context::ServerHandle handle = context.handle_;
    QINMO_DEBUG("handle connect 3. handleId=", static_cast<int>(handle));

    while (true)
    {
        if (Context::ServerHandle::Reset == handle)
        {
            context.reset();
            context.parse(buffer, headersFunc_, messageFunc_, completeFunc_);
            handle = context.handle_;
            QINMO_DEBUG("handle connect 3. Reset in loop. handleId=", static_cast<int>(handle));
        }
        else
        {
            if (Context::ServerHandle::Close == handle)
                conn->close();
            else if (Context::ServerHandle::Shutdown == handle)
                conn->shutdown();

            QINMO_DEBUG("handle connect 3. Quit loop. handleId=", static_cast<int>(handle));
            break;
        }
    }
}



void Server::onMessage(const RTcpConnPtr& conn, PacketBuffer& buffer, Timestamp timestamp)
{
    Context& context = contexts_.getContext(conn);
    if (nullptr == context.buffer)
        context.buffer = &buffer;

    QINMO_DEBUG("enter parse in http server");
    context.parse(buffer, headersFunc_, messageFunc_, completeFunc_);
    QINMO_DEBUG("quit parse in http server.");

    handleConnect(conn, context, buffer);
}

void Server::connect(const RTcpConnPtr& conn)
{
    contexts_.add(conn);
    Context& context = contexts_.getContext(conn);

    // set event function if exists response-func
    if (bodyFunc_)
    {
        conn->setHighWaterMarkFunc(
            waterMark_,
            [&context](const RTcpConnPtr&, std::size_t) -> void
            {
                context.isWaterMark_ = true;
            });
        conn->setWriteCompleteFunc(
            [this, &context](const RTcpConnPtr& conn) -> void
            {
                QINMO_DEBUG("enter Response func, fd=", conn->getfd());
                context.isWaterMark_ = false;

                while (!context.isWaterMark_
                    && Response::State::HeadersSent == context.response_.state_
                    && (Request::ParseState::Body == context.request_.state_ ||
                        Request::ParseState::Complete == context.request_.state_) )
                {
                    bodyFunc_(context);
                    handleConnect(conn, context, *context.buffer);
                }

                QINMO_DEBUG("quit Response func, fd=", conn->getfd());
            });
    }

    conn->setPeerShutdownFunc(
        [this, &context](const RTcpConnPtr& conn) -> void
        {
            QINMO_DEBUG(Request::ParseState::Complete == context.request_.state_,
                Request::ParseState::Body == context.request_.state_,
                BodyFrame::CloseDelimited == context.request_.frame_);

            if (BodyFrame::CloseDelimited == context.request_.frame_ &&
                Request::ParseState::Body == context.request_.state_ )
            {
                context.request_.state_ = Request::ParseState::Complete;

                if (completeFunc_)
                    completeFunc_(context);

                context.checkKeepAlive(false);
            }

            if (Request::ParseState::Complete != context.request_.state_)
                context.serHandle(Context::ServerHandle::Close);

            handleConnect(conn, context);
        });

    if (connectFunc_)
        connectFunc_(context);
}

void Server::disconnect(const RTcpConnPtr& conn)
{
    if (disconnectFunc_)
        disconnectFunc_(contexts_.getContext(conn));

    contexts_.release(conn);
}

} // namespace qinmo::net::http
