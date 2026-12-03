#pragma once

#include "qinmo/net/ReactorTcpConnection.h"
#include <unordered_map>

namespace qinmo::net
{

namespace http
{

template <typename ContextType>
class UserContexts
{
public:
    void add(qinmo::net::CRTcpConnPtr ptr);
    void release(qinmo::net::CRTcpConnPtr ptr);

    ContextType& getContext(qinmo::net::CRTcpConnPtr ptr);

private:
    static thread_local std::unordered_map<const qinmo::net::ReactorTcpConnection*, ContextType> contexts_;

};
} // namespace http
} // namespace qinmo::net
