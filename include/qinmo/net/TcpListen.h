#pragma once

#include "TcpConnect.h"

/// @namespace qinmo
namespace qinmo
{
/// @namespace qinmp::net
namespace net
{

/// @brief encapsulate listen socket
/// @note example: TcpListen listen = TcpListen::createRaw(InetAddr(), SockFlags::NonBlocking | SockFlags::CloseOnExec);
class TcpListen
{
public:
    /// @brief create a listen socket
    /// @return use move construct
    /// @note better to check whether the returned value is valid: call isValid()
    static TcpListen createRaw(const InetAddr& addr, SockFlags flags = SockFlags::None) noexcept;
    /// @brief equal to createRaw(addr, SockFlags::NonBlocking | SockFlags::CloseOnExec)
    /// @note better to check whether the returned value is valid: call isValid()
    static TcpListen createNonBlockOrDie(const InetAddr& addr) noexcept;

public:
    TcpListen() noexcept;
    ~TcpListen() = default;

    TcpListen(const TcpListen&) = delete;
    TcpListen& operator=(const TcpListen&) = delete;

    TcpListen(TcpListen&&) noexcept = default;
    TcpListen& operator=(TcpListen&&) noexcept = default;

public:
    /// @return return true it has been initialized
    bool isValid() const noexcept;
    bool isBind() const noexcept;
    bool isListen() const noexcept;
    /// @brief get current file descriptor
    int getfd() const noexcept;
    /// @brief get local address
    /// @note need to Check if the returned InetAddr is valid : Call functions isIPv4() and isIPv6()
    InetAddr getLocalAddr() const noexcept;
    /// @brief get peer address
    /// @note need to Check if the returned InetAddr is valid : Call functions isIPv4() and isIPv6()
    InetAddr getPeerAddr() const noexcept;

    ssize_t recv(char* buf, size_t len) noexcept;
    ssize_t send(const char* buf, size_t len) noexcept;
    /// @brief bind local address
    bool bind(const InetAddr& addr) noexcept;
    /// @brief listen client socket
    bool listen(int num = 128) noexcept;
    /// @return a new SocketTCP object
    /// @param addr output client `InetAddr`
    /// @note must check whether InetAddr and SocketTCP is invalid
    TcpConnect accept(InetAddr& addr, SockFlags flags = SockFlags::None) noexcept;
    /// @brief equal to accept(addr, SockFlags::NonBlocking | SockFlags::CloseOnExec)
    TcpConnect acceptNonBlockOrDie(InetAddr& addr) noexcept;
    /// @note isValid function return false After call close
    bool close() noexcept;

    /// @brief set whether to enable port reuse
    bool setReusePort(bool enable) noexcept;
    /// @brief set whether to enable addres reuse
    bool setReuseAddr(bool enable) noexcept;

private:
    TcpListen(SocketTCP&& sock) noexcept;

    enum class TcpListenState : char
    {
        Created = 0,
        Bound = 1,
        Listening = 2
    };

private:
    SocketTCP sock_;
    TcpListenState state_;

};
} // namespace net
} // namespace qinmo