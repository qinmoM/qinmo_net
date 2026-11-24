#pragma once

#include "qinmo/net/http/Types.h"
#include "qinmo/net/http/Headers.h"

namespace qinmo::net::http
{

struct Response
{
    enum class State
    {
        Init,
        HeadersSent,
        Complete,
        Error
    };

    Version version_ = Version::Unknown;
    StateCode stateCode_ = StateCode::Unknown;
    std::string stateMessage_;

    Headers headers_;

    State state_ = State::Init;
    BodyFrame frame_ = BodyFrame::None;
    std::size_t length_ = 0;
    std::size_t currLength_ = 0;
    bool isSetKeepAlive_ = false;
    bool isKeepAlive_ = false;
    bool shutdownAfterWrite_ = false;
};
} // namespace qinmo::net::http
