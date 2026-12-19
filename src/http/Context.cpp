#include "qinmo/net/http/Context.h"
#include "qinmo/net/PacketBuffer.h"
#include "qinmo/tool/Logger.h"

namespace qinmo::net::http
{


void Context::conClose()
{
    serHandle(ServerHandle::Close);
}

bool Context::conShouldClose() const
{
    return ServerHandle::Close == handle_;
}



Method Context::reqMethod() const
{
    return request_.method_;
}

Version Context::reqVersion() const
{
    return request_.version_;
}

std::string Context::reqPath() const
{
    return request_.path_;
}

std::string Context::reqQuery() const
{
    return request_.query_;
}

bool Context::reqHasHeader(qinmo::StringView name) const
{
    return request_.headers_.has(name);
}

bool Context::reqSingleHeader(qinmo::StringView& nameToValue) const
{
    return request_.headers_.getSingle(nameToValue, nameToValue);
}

std::vector<qinmo::StringView> Context::reqAllHeaders(qinmo::StringView name) const
{
    return request_.headers_.getAll(name);
}

qinmo::StringView Context::reqBody() const
{
    return qinmo::StringView(request_.body_.data(), request_.body_.size());
}

Context::Error Context::resLastError()
{
    return lastError_;
}



bool Context::resSetVersion(Version version)
{
    cleanError();

    if (Response::State::Init != response_.state_)
        return handleError(Error::InvalidState);
    if (!parse_.isValid(version))
        return handleError(Error::InvalidArgument);

    response_.version_ = version;
    return true;
}

bool Context::resSetStateCode(StateCode stateCode)
{
    cleanError();

    if (Response::State::Init != response_.state_)
        return handleError(Error::InvalidState);
    if (!parse_.isValid(stateCode))
        return handleError(Error::InvalidArgument);

    response_.stateCode_ = stateCode;
    return true;
}

bool Context::resSetStateMessage(qinmo::StringView sv)
{
    cleanError();

    if (Response::State::Init != response_.state_)
        return handleError(Error::InvalidState);

    for (char c : sv)
    {
        if (!parse_.isValidStateMessageChar(c))
            return handleError(Error::InvalidArgument);
    }

    response_.stateMessage_ = std::string(sv.data(), sv.size());
    return true;
}

bool Context::resSetHeader(qinmo::StringView name, qinmo::StringView value)
{
    cleanError();

    if (Response::State::Init != response_.state_)
        return handleError(Error::InvalidState);
    if (!parse_.isValidFieldName(name) || !parse_.isValidFieldValue(value))
        return handleError(Error::InvalidArgument);

    std::string n(name.data(), name.size());
    for (char& c : n)
        c = qinmo::toLower(c);

    if (n == "connection" || n == "transfer-encoding" || n == "content-length")
        return handleError(Error::InvalidArgument);

    response_.headers_.add(name, value);
    return true;
}


bool Context::resSend(qinmo::StringView sv)
{
    cleanError();

    if (Response::State::Complete == response_.state_ || Response::State::Error == response_.state_)
        return handleError(Error::InvalidState);
    if (sv.empty())
        return handleError(Error::InvalidArgument);
    if (Method::Head == request_.method_)
        return handleError(Error::BodyNotAllowed);

    if (Response::State::HeadersSent == response_.state_)
    {
        if (BodyFrame::Length == response_.frame_)
        {
            // check whether the length is greater than specified value
            if (sv.size() > response_.length_ - response_.currLength_)
                return responseError() && handleError(Error::LengthNotMatched);

            // send body-pair
            if (!sendBodyByMode(sv))
                return handleError(Error::InternalError);

            // modify state
            response_.currLength_ += sv.size();
        }
        else if (BodyFrame::Chunked == response_.frame_)
        {
            // send response body-pair
            if (!sendBodyByMode(sv))
                return handleError(Error::InternalError);
        }
        else if (BodyFrame::CloseDelimited == response_.frame_)
        {
            // send response body-pair
            if (!sendBodyByMode(sv))
                return handleError(Error::InternalError);
        }
    }
    else if (Response::State::Init == response_.state_)
    {
        // fill default values and verify header
        if (!fillDefault())
            return handleError(Error::InvalidState);
        if (!parse_.verifyHeaders(response_))
            return handleError(Error::InvalidArgument);

        if (BodyFrame::Length == response_.frame_)
        {
            // check whether it exceeds the specified byte-count
            if (sv.size() > response_.length_)
                return responseError() && handleError(Error::LengthNotMatched);

            // build and send response header  and  send response body-pair
            if (!sendResponseHeaderByMode() || !sendBodyByMode(sv))
                return handleError(Error::InternalError);

            // modify state
            response_.state_ = Response::State::HeadersSent;
            response_.currLength_ += sv.size();
        }
        else if (BodyFrame::Chunked == response_.frame_)
        {
            // build and send response header  and  send response body-pair
            if (!sendResponseHeaderByMode() || !sendBodyByMode(sv))
                return handleError(Error::InternalError);

            // modify state
            response_.state_ = Response::State::HeadersSent;
        }
        else if (BodyFrame::CloseDelimited == response_.frame_)
        {
            // build and send response header  and  send response body-pair
            if (!sendResponseHeaderByMode() || !sendBodyByMode(sv))
                return handleError(Error::InternalError);

            // modify state
            response_.state_ = Response::State::HeadersSent;
        }
    }

    return true;
}

bool Context::resEnd()
{
    cleanError();

    if (Response::State::Error == response_.state_
        || Response::State::Complete == response_.state_)
        return handleError(Error::InvalidState);

    if (Response::State::Init == response_.state_)
    {
        // fill default values and verify header
        if (!fillDefault())
            return handleError(Error::InvalidState);
        if (!parse_.verifyHeaders(response_))
            return handleError(Error::InvalidArgument);

        // only send head if is HEAD request
        if (Method::Head == request_.method_)
        {
            // build and send response header
            if (!sendResponseHeaderByMode())
                return handleError(Error::InternalError);

            // modify state
            response_.state_ = Response::State::Complete;
            checkKeepAlive(true);

            return true;
        }

        if (BodyFrame::Length == response_.frame_)
        {
            // check whether the length is not equal to specified value
            if (response_.currLength_ != response_.length_)
                return responseError() && handleError(Error::LengthNotMatched);

            // build and send response header
            if (!sendResponseHeaderByMode())
                return handleError(Error::InternalError);
        }
        else if (BodyFrame::Chunked == response_.frame_)
        {
            // build and send response header  and  send terminator to client
            if (!sendResponseHeaderByMode() || !sendBodyByMode(qinmo::StringView()))
                return handleError(Error::InternalError);
        }
        else if (BodyFrame::CloseDelimited == response_.frame_)
        {
            // build and send response header
            if (!sendResponseHeaderByMode())
                return handleError(Error::InternalError);

            // shutdown connection
            conn_->shutdown();
        }
    }
    else if (Response::State::HeadersSent == response_.state_)
    {
        if (BodyFrame::Length == response_.frame_)
        {
            // check whether the length is not equal to specified value
            if (response_.currLength_ != response_.length_)
                return responseError() && handleError(Error::LengthNotMatched);
        }
        else if (BodyFrame::Chunked == response_.frame_)
        {
            // send terminator to client
            if (!sendBodyByMode(qinmo::StringView()))
                return handleError(Error::InternalError);
        }
        else if (BodyFrame::CloseDelimited == response_.frame_)
        {
            // shutdown connection
            conn_->shutdown();
        }
    }

    // modify state
    response_.state_ = Response::State::Complete;
    checkKeepAlive(true);

    return true;
}

bool Context::resSetLength(std::size_t num)
{
    cleanError();

    if (Response::State::Init != response_.state_)
        return handleError(Error::InvalidState);

    response_.frame_ = BodyFrame::Length;
    response_.length_ = num;
    return true;
}

bool Context::resSetChunked()
{
    cleanError();

    if (Response::State::Init != response_.state_)
        return handleError(Error::InvalidState);

    response_.frame_ = BodyFrame::Chunked;
    return true;
}

bool Context::resSetCloseUnlimited()
{
    cleanError();

    if (Response::State::Init != response_.state_)
        return handleError(Error::InvalidState);

    response_.frame_ = BodyFrame::CloseDelimited;
    return true;
}

bool Context::resSetKeepAlive(bool isKeepAlive)
{
    cleanError();

    if (Response::State::Init != response_.state_)
        return handleError(Error::InvalidState);

    response_.isSetKeepAlive_ = true;
    response_.isKeepAlive_ = isKeepAlive;
    return true;
}



Context::Context(qinmo::net::RTcpConnPtr conn, bool isSaveBody)
    : conn_(conn)
    , isSaveBody_(isSaveBody)
{ }



void Context::parse(qinmo::net::PacketBuffer& buffer, ContextFunc& headers, MessageFunc& message, ContextFunc& complete)
{
    while (true)
    {
        // obtain the current buffer data
        qinmo::StringView sv;
        buffer.peekAll(sv);
        if (sv.empty())
            break;

        if (Request::ParseState::RequestLine == request_.state_)
        {
            // check whether the end of request line has been reached
            std::size_t pos = sv.find("\r\n");
            if (qinmo::StringView::npos == pos)
                break;

            // parse failed
            if (!parse_.parseRequestLine(sv.subview(0, pos), request_.method_, request_.path_, request_.query_, request_.version_))
            {
                request_.state_ = Request::ParseState::Error;
                serHandle(ServerHandle::Close);
                QINMO_DEBUG("Parse request-line failed: ", sv);
                break;
            }

            // parse successful
            QINMO_DEBUG("Parse request-line successful: method:", static_cast<int>(request_.method_),
                " path-query:", request_.path_, '-', request_.query_,
                " version:", static_cast<int>(request_.version_));
            std::string s;
            buffer.retrieveString(pos + 2, s);
            request_.state_ = Request::ParseState::Headers;
        }
        else if (Request::ParseState::Headers == request_.state_)
        {
            // check whether the end of request line has been reached
            std::size_t pos = sv.find("\r\n");
            if (qinmo::StringView::npos == pos)
                break;

            // parse headers
            if (0 != pos && !parse_.parseHeader(sv.subview(0, pos), request_.headers_))
            {
                request_.state_ = Request::ParseState::Error;
                serHandle(ServerHandle::Close);
                QINMO_DEBUG("Parse Header failed: ", sv);
                break;
            }

            // parse successful
            QINMO_DEBUG("Rarse Header successful: ", sv.subview(0, pos));
            std::string s;
            buffer.retrieveString(pos + 2, s);

            // end of header
            if (0 == pos)
            {
                // verify header
                if (!parse_.verifyHeaders(request_))
                {
                    serHandle(ServerHandle::Close);
                    break;
                }

                request_.state_ = Request::ParseState::Body;

                if (headers)
                    headers(*this);

                // handle for finish directly in length mode
                if (BodyFrame::Length == request_.frame_ && 0 == request_.length_)
                {
                    request_.state_ = Request::ParseState::Complete;

                    if (complete)
                        complete(*this);

                    checkKeepAlive(false);
                }
            }
        }
        else if (Request::ParseState::Body == request_.state_)
        {
            if (BodyFrame::Length == request_.frame_)
            {
                std::size_t num = std::min(sv.size(), request_.length_ - request_.currLength_);
                std::string s;
                buffer.retrieveString(num, s);

                // modify state
                request_.currLength_ += num;
                if (isSaveBody_)
                    request_.body_.append(s);

                if (message)
                    message(*this, qinmo::StringView(s.data(), s.size()));

                // complete body
                if (request_.currLength_ == request_.length_)
                {
                    request_.state_ = Request::ParseState::Complete;

                    if (complete)
                        complete(*this);

                    checkKeepAlive(false);
                }
            }
            else if (BodyFrame::Chunked == request_.frame_)
            {
                if (request_.isDigit_)
                {
                    std::size_t pos = sv.find("\r\n");
                    if (qinmo::StringView::npos == pos)
                        break;

                    if (0 == pos)
                    {
                        serHandle(ServerHandle::Close);
                        break;
                    }

                    std::size_t num = 0;
                    std::string temp(sv.data(), pos);
                    for (char c : temp)
                    {
                        if (! (qinmo::isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) )
                        {
                            request_.state_ = Request::ParseState::Error;
                            serHandle(ServerHandle::Close);
                            QINMO_DEBUG("parse length failed");
                            break;
                        }
                    }
                    try { num = std::stoul(temp, nullptr, 16); }
                    catch(...)
                    {
                        request_.state_ = Request::ParseState::Error;
                        serHandle(ServerHandle::Close);
                        QINMO_DEBUG("parse length failed");
                        break;
                    }
                    std::string s;
                    buffer.retrieveString(pos + 2, s);
                    request_.targetCount_ = num;
                    request_.isDigit_ = false;
                }
                else
                {
                    if (request_.targetCount_ == request_.currCount_)
                    {
                        if (sv.size() < 2)
                            break;

                        std::string s;
                        buffer.retrieveString(2, s);
                        if ("\r\n" != s)
                        {
                            request_.state_ = Request::ParseState::Error;
                            serHandle(ServerHandle::Close);
                            QINMO_DEBUG("parse body failed");
                            break;
                        }

                        if (0 == request_.targetCount_)
                        {
                            request_.state_ = Request::ParseState::Complete;

                            if (complete)
                                complete(*this);

                            checkKeepAlive(false);
                        }

                        request_.targetCount_ = 0;
                        request_.currCount_ = 0;
                        request_.isDigit_ = true;
                    }
                    else
                    {
                        std::size_t num = std::min(sv.size(), request_.targetCount_ - request_.currCount_);
                        std::string s;
                        buffer.retrieveString(num, s);

                        request_.currCount_ += num;
                        if (isSaveBody_)
                            request_.body_.append(s);

                        if (message)
                            message(*this, qinmo::StringView(s.data(), s.size()));
                    }
                }
            }
            else if (BodyFrame::CloseDelimited == request_.frame_)
            {
                std::string s;
                buffer.retrieveAll(s);

                // modify state
                if (isSaveBody_)
                    request_.body_.append(s);

                if (message)
                    message(*this, qinmo::StringView(s.data(), s.size()));
            }
        }
        else if (Request::ParseState::Complete == request_.state_)
        {
            break;
        }
    }
}

void Context::reset()
{
    QINMO_DEBUG("reset in Context: fd:", conn_->getfd());
    request_ = Request{};
    response_ = Response{};
    handle_ = ServerHandle::None;
    lastError_ = Error::None;
    isWaterMark_ = false;
}



void Context::cleanError()
{
    lastError_ = Error::None;
}

bool Context::handleError(Error type)
{
    lastError_ = type;
    return false;
}

void Context::checkKeepAlive(bool checkRequest)
{
    if (checkRequest && (Request::ParseState::Complete != request_.state_) ||
        !checkRequest && (Response::State::Complete != response_.state_) )
        return;

    if (response_.isKeepAlive_)
        serHandle(ServerHandle::Reset);
    else
        serHandle(ServerHandle::Shutdown);
}

void Context::serHandle(ServerHandle handle)
{
    if (ServerHandle::Close == handle_ || ServerHandle::None == handle || handle_ == handle)
        return;

    if (ServerHandle::None == handle_ || ServerHandle::Close == handle)
    {
        handle_ = handle;
        return;
    }

    if ((ServerHandle::Reset == handle && ServerHandle::Shutdown == handle_)
        || (ServerHandle::Shutdown == handle && ServerHandle::Reset == handle_))
    {
        QINMO_ERROR("reset and shutdown cannot be called together");
    }
}

bool Context::responseError()
{
    serHandle(ServerHandle::Close);
    response_.state_ = Response::State::Error;
    return false;
}

bool Context::sendResponseHeaderByMode()
{
    if (BodyFrame::None == response_.frame_)
    {
        QINMO_FATAL("must not be BodyFrame::None when send header.");
        return false;
    }

    response_.headers_.add("Connection", (response_.isKeepAlive_ ? "keep-alive" : "close"));

    if (BodyFrame::Chunked == response_.frame_)
        response_.headers_.add("Transfer-Encoding", "chunked");
    else if (BodyFrame::Length == response_.frame_)
        response_.headers_.add("Content-Length", std::to_string(response_.length_));

    std::string format = formatHeader();
    if (format.empty())
        return false;

    conn_->send(format);
    return true;
}

bool Context::sendBodyByMode(qinmo::StringView sv)
{
    if (BodyFrame::None == response_.frame_)
    {
        QINMO_FATAL("must not be BodyFrame::None when send body.");
        return false;
    }

    if (BodyFrame::Chunked == response_.frame_)
    {
        std::string str;
        if (sv.empty())
        {
            str = "0\r\n";
        }
        else
        {
            std::ostringstream oss;
            oss << std::hex << sv.size() << "\r\n";
            str = oss.str();
        }
        if (!sv.empty())
            str.append(sv.data(), sv.size());

        str += "\r\n";
        conn_->send(str);
    }
    else if (BodyFrame::Length == response_.frame_ || BodyFrame::CloseDelimited == response_.frame_)
    {
        std::string str(sv.data(), sv.size());
        conn_->send(str);
    }

    return true;
}

bool Context::fillDefault()
{
    if (!parse_.isValid(response_.version_))
        response_.version_ = request_.version_;

    if (!parse_.isValid(response_.stateCode_))
        response_.stateCode_ = StateCode::Code200;

    if (response_.stateMessage_.empty())
    {
        switch (response_.stateCode_)
        {
            case StateCode::Code200: response_.stateMessage_ = std::string("OK"); break;
            case StateCode::Code201: response_.stateMessage_ = std::string("Created"); break;
            case StateCode::Code400: response_.stateMessage_ = std::string("Bad Request"); break;
            case StateCode::Code401: response_.stateMessage_ = std::string("Unauthorized"); break;
            case StateCode::Code403: response_.stateMessage_ = std::string("Forbidden"); break;
            case StateCode::Code404: response_.stateMessage_ = std::string("Not Found"); break;
            case StateCode::Code409: response_.stateMessage_ = std::string("Conflict"); break;
            case StateCode::Code422: response_.stateMessage_ = std::string("Unprocessable Content"); break;
            case StateCode::Code500: response_.stateMessage_ = std::string("Internal Server Error"); break;
            default:
            {
                QINMO_ERROR("Unreachable in normal logic");
            }
        }
    }

    if (!response_.isSetKeepAlive_)
    {
        response_.isSetKeepAlive_ = true;
        if (BodyFrame::CloseDelimited == request_.frame_)
            response_.isKeepAlive_ = false;
        else if (!request_.headers_.has("Connection"))
            response_.isKeepAlive_ = (Version::Http11 == response_.version_);
        else
            response_.isKeepAlive_ = request_.isKeepAlive_;
    }

    if (BodyFrame::None == response_.frame_)
    {
        if (Version::Http10 == response_.version_ && response_.isKeepAlive_)
            return false;

        response_.frame_ = (Version::Http10 == response_.version_ ? BodyFrame::CloseDelimited : BodyFrame::Chunked);
    }

    return true;
}

std::string Context::formatHeader() const
{
    std::string res;
    res.reserve(512);

    switch (response_.version_)
    {
        case Version::Http10: res += "HTTP/1.0"; break;
        case Version::Http11: res += "HTTP/1.1"; break;
        default:
        {
            QINMO_FATAL("must be version code when format.");
            return std::string();
        }
    }
    res += ' ';

    switch (response_.stateCode_)
    {
        case StateCode::Code200: res += "200"; break;
        case StateCode::Code201: res += "201"; break;
        case StateCode::Code400: res += "400"; break;
        case StateCode::Code401: res += "401"; break;
        case StateCode::Code403: res += "403"; break;
        case StateCode::Code404: res += "404"; break;
        case StateCode::Code409: res += "409"; break;
        case StateCode::Code422: res += "422"; break;
        case StateCode::Code500: res += "500"; break;
        default:
        {
            QINMO_FATAL("must be valid state code when format.");
            return std::string();
        }
    }
    res += ' ';

    res = res + response_.stateMessage_ + "\r\n";

    const Headers::HeadersType& headers = response_.headers_.headers_;
    for (std::size_t i = 0; i < headers.size(); ++i)
        res = res + headers[i].first + ": " + headers[i].second + "\r\n";

    res += "\r\n";
    return res;
}

} // namespace qinmo::net::http
