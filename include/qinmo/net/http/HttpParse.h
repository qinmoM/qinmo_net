#pragma once

#include "qinmo/net/http/Request.h"
#include "qinmo/net/http/Response.h"

namespace qinmo::net::http
{

class HttpParse
{
public:
    /// @brief write into `xxxVal` only when returing true
    /// @param sv string to parse
    bool parseRequestLine(qinmo::StringView sv, Method& methodVal, std::string& pathVal, std::string& queryVal, Version& versionVal) const
    {
        Method method = Method::Unknown;
        qinmo::StringView path = "";
        qinmo::StringView query = "";
        Version version = Version::Unknown;
        qinmo::StringView temp;

        std::size_t pos = sv.find(' ');
        if (qinmo::StringView::npos == pos || 0 == pos)
            return false;

        temp = sv.subview(0, pos);
        sv.remove_prefix(pos + 1);
        if (!sv.empty() && ' ' == sv[0])
            return false;

        // parse method
        if ("GET" == temp)
            method = Method::Get;
        else if ("POST" == temp)
            method = Method::Post;
        else if ("HEAD" == temp)
            method = Method::Head;
        else if ("PUT" == temp)
            method = Method::Put;
        else if ("DELETE" == temp)
            method = Method::Delete;

        if (method == Method::Unknown)
            return false;


        pos = sv.find(' ');
        if (qinmo::StringView::npos == pos || 0 == pos)
            return false;

        temp = sv.subview(0, pos);
        sv.remove_prefix(pos + 1);

        // parse path and query
        std::size_t decollator = temp.find('?');
        if (qinmo::StringView::npos == decollator)
        {
            path = temp;
        }
        else
        {
            path = qinmo::StringView(temp.data(), decollator);
            query = qinmo::StringView(temp.data() + decollator + 1, temp.size() - decollator - 1);
        }


        pos = sv.find(' ');
        if (qinmo::StringView::npos != pos || 8 != sv.size())
            return false;

        temp = sv;

        // parse version
        if ("HTTP/1.0" == temp)
            version = Version::Http10;
        else if ("HTTP/1.1" == temp)
            version = Version::Http11;

        if (version == Version::Unknown)
            return false;

        methodVal = method;
        pathVal = std::string(path.data(), path.size());
        queryVal = std::string(query.data(), query.size());
        versionVal = version;
        return true;
    }

    /// @brief write into `headers` only when returing true
    /// @param sv string to parse
    bool parseHeader(qinmo::StringView sv, Headers& headers) const
    {
        std::size_t pos = sv.find(':');
        if (qinmo::StringView::npos == pos || 0 == pos)
            return false;

        qinmo::StringView name = sv.subview(0, pos);
        qinmo::StringView value = sv.subview(pos + 1);

        // -- name --
        if (!isValidFieldName(name))
            return false;

        // -- value --
        pos = value.find_first_not_of(" \t");
        if (qinmo::StringView::npos == pos)
            pos = value.size();

        value.remove_prefix(pos);

        if (!value.empty())
        {
            pos = value.find_last_not_of(" \t");
            value.remove_suffix(value.size() - pos - 1);
        }

        if (!isValidFieldValue(value))
            return false;

        headers.add(name, value);
        return true;
    }



    bool verifyHeaders(Request& request) const
    {
        Headers& headers = request.headers_;

        qinmo::StringView sv;

        // Connection
        if (headers.has("Connection"))
        {
            if (!headers.getSingle("Connection", sv))
                return false;

            std::string temp(sv.data(), sv.size());
            for (char& c : temp)
                c = qinmo::toLower(c);

            if ("close" == sv)
                request.isKeepAlive_ = false;
            else if ("keep-alive")
                request.isKeepAlive_ = true;
            else
                return false;
        }

        // mode
        bool hasLength = headers.has("content-length");
        bool hasChunked = headers.has("transfer-encoding");
        if (hasChunked && hasLength)
            return false;

        if (hasChunked)
        {
            if (!headers.getSingle("transfer-encoding", sv))
                return false;

            if (Version::Http10 == request.version_)
                return false;

            std::string temp = std::string(sv.data(), sv.size());
            for (char& c : temp)
                c = qinmo::toLower(c);

            if (temp != "chunked")
                return false;

            request.frame_ = BodyFrame::Chunked;
        }
        else if (hasLength)
        {
            if (!headers.getSingle("content-length", sv))
                return false;

            request.frame_ = BodyFrame::Length;
            for (char c : sv)
            {
                if (!qinmo::isDigit(c))
                    return false;
            }

            try { request.length_ = std::stoul(std::string(sv.data(), sv.size())); }
            catch(...) { return false; }
        }
        else
        {
            if (request.isKeepAlive_)
                return false;

            request.frame_ = BodyFrame::CloseDelimited;
        }

        return true;
    }

    bool verifyHeaders(Response& response) const
    {
        if (BodyFrame::Chunked == response.frame_)
        {
            if (Version::Http10 == response.version_)
                return false;
        }
        else if (BodyFrame::Length == response.frame_)
        {
            ;
        }
        else if (BodyFrame::CloseDelimited == response.frame_)
        {
            if (response.isKeepAlive_)
                return false;
        }
        else
        {
            return false;
        }

        return true;
    }



    bool isValidFieldName(qinmo::StringView sv) const
    {
        for (const char c : sv)
        {
            if (!Headers::isTokenChar(c))
                return false;
        }

        return true;
    }

    bool isValidFieldValue(qinmo::StringView sv) const
    {
        for (const char c : sv)
        {
            if (!Headers::isValidValue(static_cast<unsigned char>(c)))
                return false;
        }

        return true;
    }

    bool isValidStateMessageChar(char c) const
    {
        return c < 0 || '\t' == c || (' ' <= c && 127 > c);
    }



    bool isValid(Method method) const
    {
        switch (method)
        {
            case Method::Get:
            case Method::Head:
            case Method::Post:
            case Method::Put:
            case Method::Delete:
                return true;
            default:
                return false;
        }
    }

    bool isValid(Version version) const
    {
        switch (version)
        {
            case Version::Http10:
            case Version::Http11:
                return true;
            default:
                return false;
        }
    }

    bool isValid(StateCode stateCode) const
    {
        switch (stateCode)
        {
            case StateCode::Code200:
            case StateCode::Code201:
            case StateCode::Code400:
            case StateCode::Code401:
            case StateCode::Code403:
            case StateCode::Code404:
            case StateCode::Code409:
            case StateCode::Code422:
            case StateCode::Code500:
                return true;
            default:
                return false;
        }
    }

};
} // namespace qinmo::net::http