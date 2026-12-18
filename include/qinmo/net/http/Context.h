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
        BodyNotAllowed,     // not close connection, not allowed send body in current response
        LengthNotMatched,   // close connection, not matched in `Length` mode
        InternalError       // close connection, internal error and prefer to terminate program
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
    /// @note Possible `Error` values in `getLastError` after return `false`:
    /// @note - `InvalidState`: Only be used before calling `resSend()`
    /// @note - `InvalidArgument`: Must be an enum value other than `Unknown` and non-casting
    bool resSetVersion(Version version);
    /// @note Possible `Error` values in `getLastError` after return `false`:
    /// @note - `InvalidState`: Only be used before calling `resSend()`
    /// @note - `InvalidArgument`: Must be an enum value other than `Unknown` and non-casting
    bool resSetStateCode(StateCode stateCode);
    /// @note Possible `Error` values in `getLastError` after return `false`:
    /// @note - `InvalidState`: Only be used before calling `resSend()`
    bool resSetStateMessage(qinmo::StringView sv);
    /// @note Possible `Error` values in `getLastError` after return `false`:
    /// @note - `InvalidState`: Only be used before calling `resSend()`
    /// @note - `InvalidArgument`: have the name or value contains invalid characters  or  any disallowed name
    /// @note - `InvalidArgument`: The following names are disallowed:
    /// @note - - `Content-Length`/`Transfer-Encoding` : use `resSetLength()`/`resSetChunked()` instead
    /// @note - - `Connection` : use `resSetKeepAlive()` instead
    bool resSetHeader(qinmo::StringView name, qinmo::StringView value);

    /// @brief Send part-body
    /// @note The first call, implicitly sends response header
    /// @note Auto-assemble CRTL and size in chunked mode
    /// @note Do not send 0-byte data, Use `resEnd()` to send the terminator in chunked mode
    /// @note Possible `Error` values in `getLastError` after return `false`:
    /// @note - `InvalidState`: Only be used before calling `resEnd()`, do not call after closed, and check header(must specify mode in http/1.0 and `Keep-alive`...)
    /// @note - `InvalidArgument`: Empty `sv`, or error by mode-related(such as set chunked mode in http/1.0)
    /// @note - `BodyNotAllowed` : Do not send body in `HEAD` method
    /// @note - `LengthNotMatched`: Failed to matched length in length mode
    /// @note - `InternalError`: Internal error, perfer to terminate process
    bool resSend(qinmo::StringView sv);
    /// @brief Used to send the terminator in Chunked mode; check whether the length is sufficient in Length mode; shutdown connection in Unlimited mode
    /// @note The first call without call `resSend()`, implicitly sends response header
    /// @note Must call this to terminate even in any mode
    /// @note Possible `Error` values in `getLastError` after return `false`:
    /// @note - `InvalidState`: Do not call repeatedly or after closed, and check header(must specify mode in http/1.0 and `Keep-alive`...)
    /// @note - `InvalidArgument`: Error by mode-related(such as set chunked mode in http/1.0)
    /// @note - `LengthNotMatched`: Failed to matched length in length mode
    /// @note - `InternalError`: Internal error, perfer to terminate process
    bool resEnd();

    /// @brief Change to `Content-Length` mode
    /// @param num Length of all data
    /// @note Auto-write `Content-Length` to header.
    /// @note Possible `Error` values in `getLastError` after return `false`:
    /// @note - `InvalidState`: Only be used before calling `resSend()`
    bool resSetLength(std::size_t num);
    /// @brief Change to `Transfer-Encoding:chunked` mode
    /// @note Auto-write `Transfer-Encoding: chunked` to response header.
    /// @note Possible `Error` values in `getLastError` after return `false`:
    /// @note - `InvalidState`: Only be used before calling `resSend()`
    bool resSetChunked();
    /// @brief Change to `Unlimited` mode: send body indefinitely until the connection is closed to indicate completion
    /// @note Only available in `Connection: close`
    /// @note Possible `Error` values in `getLastError` after return `false`:
    /// @note - `InvalidState`: Only be used before calling `resSend()`
    bool resSetCloseUnlimited();
    /// @brief Determine whether keep-alive
    /// @note Only available without `Unlimited` mode
    /// @note Auto-write `Connection` to response header
    /// @note Possible `Error` values in `getLastError` after return `false`:
    /// @note - `InvalidState`: Only be used before calling `resSend()`
    bool resSetKeepAlive(bool isKeepAlive = true);
    /// @brief Obtain last error that res-related
    /// @note Updated after each call to function that res-related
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
    /// @note Must in valid mode(not be `None`)
    bool sendResponseHeaderByMode();
    /// @note Must in valid mode(not be `None`)
    bool sendBodyByMode(qinmo::StringView sv);
    bool fillDefault();
    /// @note Return empty if failed to format
    /// @note Must in valid stateCode and version (after `fillDefault`)
    std::string formatHeader() const;

    Request request_;
    Response response_;
    qinmo::net::RTcpConnPtr conn_;
    HttpParse parse_;

    PacketBuffer* buffer = nullptr;     // For friend classes. Honestly, this is a bad idea.

    ServerHandle handle_ = ServerHandle::None;
    Error lastError_ = Error::None;
    const bool isSaveBody_;
    bool isWaterMark_ = false;
};
} // namespace http
} // namespace qinmo::net
