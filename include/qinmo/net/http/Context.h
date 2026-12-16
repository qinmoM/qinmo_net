#pragma once

#include "qinmo/net/ReactorTcpServer.h"
#include "qinmo/net/http/HttpParse.h"

namespace qinmo::net
{

class PacketBuffer;
class Server;


namespace http
{


class Context;

using ContextFunc = std::function<void(Context&)>;
using MessageFunc = std::function<void(Context&, qinmo::StringView)>;



class Context
{
public:
    enum class ServerHandle
    {
        None,
        Shutdown,
        Close,
        Reset
    };

    enum class Error
    {
        None,
        InvalidState,       // not close connection, function must not be called in current state
        InvalidArgument,    // not close connection, invalid arguments
        LengthNotMatched,   // close connection, not matched in `Length` mode
        InternalError,      // close connection, internal error and prefer to terminate program
    };

    friend class Server;

public:
/*
        context-related
*/
    /// @brief Close this connection
    void conClose();
    /// @return Return true if connect will be close
    bool conShouldClose() const;
    /// @brief get raw const connection, generally used for context. (same to `connection`)
    const qinmo::net::CRTcpConnPtr conConnection() const { return conn_; }
    /// @brief get raw const connection, generally used for context
    const qinmo::net::CRTcpConnPtr connection() const { return conn_; }


/*
        request-related
*/
    Method reqMethod() const;
    Version reqVersion() const;
    std::string reqPath() const;
    std::string reqQuery() const;
    /// @return Return true if the `name` existed
    bool reqHasHeader(qinmo::StringView name) const;
    /// @param nameToValue input the field `name`, output the field `value` if return true
    /// @return Return true if the field name exists and occurs once only
    bool reqSingleHeader(qinmo::StringView& nameToValue) const;
    /// @return All of value by 'name' parameter
    std::vector<qinmo::StringView> reqAllHeaders(qinmo::StringView name) const;
    qinmo::StringView reqBody() const;


/*
        response-related
*/
    /// @note Only be used before calling `resSend()`
    bool resSetVersion(Version version);
    /// @note Only be used before calling `resSend()`
    bool resSetStateCode(StateCode stateCode);
    /// @note Only be used before calling `resSend()`
    bool resSetStateMessage(qinmo::StringView sv);
    /// @note Only be used before calling `resSend()`
    /// @note The following names are disallowed:
    /// @note - `Content-Length`/`Transfer-Encoding` : use `resSetLength()`/`resSetChunked()` instead
    /// @note - `Connection` : use `resSetKeepAlive()` instead
    /// @return Return false if the  name or value contains invalid characters  or  any disallowed name
    bool resSetHeader(qinmo::StringView name, qinmo::StringView value);

    /// @brief Send part-body
    /// @note The first call, implicitly sends response header
    /// @note Auto-assemble CRTL and size in chunked mode
    /// @note Do not send 0-byte data, Use `resEnd()` to send the terminator in chunked mode
    /// @note Only be used before calling `resEnd()`
    bool resSend(qinmo::StringView sv);
    /// @brief Used to send the terminator in Chunked mode; check whether the length is sufficient in Length mode; shutdown connection in Unlimited mode
    /// @note The first call without call `resSend()`, implicitly sends response header
    /// @note Must call this to terminate even in the length mode
    bool resEnd();

    /// @brief Change to `Content-Length` mode
    /// @param num Length of all data
    /// @note Only call this before `resSend()`
    /// @note Auto-write `Content-Length` to header
    bool resSetLength(std::size_t num);
    /// @brief Change to `Transfer-Encoding:chunked` mode
    /// @note Only call this before `resSend()`
    /// @note Auto-write `Transfer-Encoding: chunked` to response header
    bool resSetChunked();
    /// @brief Change to `Unlimited` mode: send body indefinitely until the connection is closed to indicate completion
    /// @note Only available in `Connection: close`
    /// @note Only call this before `resSend()`
    /// @note Do not write `Transfer-Encoding` or `Content-Length` to response header
    bool resSetCloseUnlimited();
    /// @brief Determine whether keep-alive
    /// @note Only available without `Unlimited` mode
    /// @note Auto-write `Connection` to response header
    bool resSetKeepAlive(bool isKeepAlive = true);
    /// @brief obtain last error that res-related
    /// @note updated after each call to function that res-related
    Error resLastError();

public:
    Context(qinmo::net::RTcpConnPtr conn, bool isSaveBody = true);

private:
    void parse(qinmo::net::PacketBuffer& buffer, ContextFunc& headers, MessageFunc& message, ContextFunc& complete);

    void reset();

private:
    void cleanError();
    bool handleError(Error type);
    void checkKeepAlive(bool checkRequest);
    void serHandle(ServerHandle handle);
    bool responseError();
    /// @note must in valid mode(not be `None`)
    bool sendResponseHeaderByMode();
    /// @note must in valid mode(not be `None`)
    bool sendBodyByMode(qinmo::StringView sv);
    bool fillDefault();
    /// @note return empty if failed to format
    /// @note must in valid stateCode and version (after `fillDefault`)
    std::string formatHeader() const;

    Request request_;
    Response response_;
    qinmo::net::RTcpConnPtr conn_;
    HttpParse parse_;

    ServerHandle handle_ = ServerHandle::None;
    Error lastError_;
    const bool isSaveBody_;
    bool isWaterMark_ = false;
};
} // namespace http
} // namespace qinmo::net
