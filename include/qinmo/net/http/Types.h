#pragma once

namespace qinmo::net::http
{

enum class Version
{
    Unknown,
    Http10,
    Http11
};


enum class StateCode
{
    Unknown,
    Code200,        // ok
    Code201,        // created
    Code400,        // bad request(format error...)
    Code401,        // unauthorized
    Code403,        // forbidden
    Code404,        // not found
    Code409,        // conflict resource state
    Code422,        // unprocessable content
    Code500         // internal server error
};


enum class Method
{
    Unknown,
    Get,
    Post,
    Head,
    Put,
    Delete
};



enum class BodyFrame
{
    None,
    Length,
    Chunked,
    CloseDelimited
};

} // namespace qinmo::net::http