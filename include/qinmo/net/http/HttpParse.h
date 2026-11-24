#pragma once

#include "qinmo/net/http/Types.h"
#include "qinmo/net/http/Headers.h"
#include "qinmo/tool/StringView.h"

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
};
} // namespace qinmo::net::http