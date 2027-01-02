#pragma once

#include "InetAddr.h"

/// @namespace qinmo
namespace qinmo
{
/// @namespace qinmp::net
namespace net
{

/// @brief encapsulate TCP socket
/// @note
///   default constructor is empty.
///   you must specify whether to Create a new instance or Attach to an existing one. Such as:
/// @note - SocketUDP sock1 = SocketUDP::createRaw(InetAddr(), SockFlags::NonBlocking | SockFlags::CloseOnExec)
/// @note - SocketUDP sock2(SocketUDP::attach(1))
class SocketUDP
{
public:
    /// @brief create a new socket, will be closed upon release
    /// @param addr only use protocol, you must re-bind() after created
    /// @note better to check whether the returned value is valid : Call function isValid()
    /// @note has no  SockFlags::CloseOnExec  in the Windows Platform
    static SocketUDP createRaw(const InetAddr& addr, SockFlags flags = SockFlags::None) noexcept;
    /// @brief equal to createRaw(InetAddr(), SockFlags::NonBlocking | SockFlags::CloseOnExec)
    static SocketUDP createNonBlockOrDie(const InetAddr& addr) noexcept;
    /// @brief attach an existing socket, will be closed upon release
    /// @param fd file descriptor
    /// @note must check whether the returned value is valid : Call function isValid()
    static SocketUDP attach(const SocketType fd) noexcept;
    /// @brief create a view, won't be closed upon release, and close() cannot be call
    /// @param fd file descriptor
    /// @note must check whether the returned value is valid : Call function isValid()
    static SocketUDP borrow(const SocketType fd) noexcept;

public:
    explicit SocketUDP() noexcept;
    ~SocketUDP();

    SocketUDP(const SocketUDP&) = delete;
    SocketUDP& operator=(const SocketUDP&) = delete;

    SocketUDP(SocketUDP&& other) noexcept;
    SocketUDP& operator=(SocketUDP&& other) noexcept;

public:
    /// @return return true if has been initialized
    bool isValid() const noexcept;
    /// @return return true if will be closed upon release
    bool isOwns() const noexcept;
    /// @brief get current file descriptor
    SocketType getfd() const noexcept;
    /// @brief return true if has been bind local address
    bool isBind() const noexcept;
    /// @brief return true if has been connect peer address
    bool isConnect() const noexcept;
    /// @brief get local address
    /// @note need to Check if the returned InetAddr is valid : Call functions isIPv4() and isIPv6()
    InetAddr getLocalAddr() const noexcept;
    /// @brief get peer address
    /// @note need to Check if the returned InetAddr is valid : Call functions isIPv4() and isIPv6()
    InetAddr getPeerAddr() const noexcept;

    ssize_t recvfrom(char* buf, size_t len, InetAddr& peer) noexcept;
    ssize_t sendto(const char* buf, size_t len, const InetAddr& peer) noexcept;
    /// @brief bind local address
    /// @param addr local address
    bool bind(const InetAddr& local) noexcept;
    /// @brief bind peer address, can be called repeatedly
    /// @param addr peer address
    bool connect(const InetAddr& peer) noexcept;
    /// @note only after connect
    ssize_t recv(char* buf, size_t len) noexcept;
    /// @note only after connect
    ssize_t send(const char* buf, size_t len) noexcept;
    bool close() noexcept;

    /// @brief set whether to enable port reuse
    bool setReusePort(bool enable) noexcept;
    /// @brief set whether to enable addres reuse
    bool setReuseAddr(bool enable) noexcept;

private:
    SocketUDP(SocketType fd, bool owns) noexcept;

private:
    static constexpr uint8_t IsBind = 1;
    static constexpr uint8_t IsConnect = 2;

    SocketType sockfd_ = g_SocketTypeEmpty;
    uint8_t state_ = 0;
    bool owns_ = false;

};

} // namespace net
} // namespace qinmo