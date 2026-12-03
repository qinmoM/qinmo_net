#pragma once

#include "qinmo/net/ReactorTcpConnection.h"
#include <unordered_map>

namespace qinmo::net
{

/// @note do not use `CRTcpConnPtr` of other threads whitin the current thread, use it only within `TcpClient` and `TcpServer` callbacks.
template <typename ContextType>
class Contexts
{
public:
    /// @brief register a context by ptr
    /// @throw runtime_error if the ptr's context is exists
    void add(qinmo::net::CRTcpConnPtr ptr, ContextType context = ContextType{})
    {
        if (contexts_.find(ptr.get()) != contexts_.end())
            throw std::runtime_error("Contexts::add: has been insert this context. fd=" + std::to_string(ptr->getfd()));

        contexts_.emplace(ptr.get(), std::move(context));
    }

    /// @brief release the context of ptr
    /// @throw runtime_error if the ptr's context is non-exists
    void release(qinmo::net::CRTcpConnPtr ptr)
    {
        if (contexts_.find(ptr.get()) == contexts_.end())
            throw std::runtime_error("Contexts::release: context is non-exists. fd=" + std::to_string(ptr->getfd()));

        contexts_.erase(ptr.get());
    }

    /// @brief get the context of ptr
    /// @throw runtime_error if the ptr's context is non-exists
    ContextType& getContext(qinmo::net::CRTcpConnPtr ptr)
    {
        auto it = contexts_.find(ptr.get());

        if (it == contexts_.end())
            throw std::runtime_error("obtain context before insert. fd=" + std::to_string(ptr->getfd()));

        return it->second;
    }

private:
    static thread_local std::unordered_map<const qinmo::net::ReactorTcpConnection*, ContextType> contexts_;

};

template <typename ContextType>
thread_local std::unordered_map<const qinmo::net::ReactorTcpConnection*, ContextType> Contexts<ContextType>::contexts_;

} // namespace qinmo::net
