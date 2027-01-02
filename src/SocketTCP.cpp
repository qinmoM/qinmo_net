#include "qinmo/net/SocketTCP.h"

namespace qinmo::net
{

SocketTCP SocketTCP::createRaw(const InetAddr& addr, SockFlags flags) noexcept
{
    if (!addr.isValid())
        return SocketTCP();

    return SocketTCP(detail::socket((addr.isIPv4() ? AF_INET : AF_INET6), SOCK_STREAM | static_cast<int>(flags)), true);
}

SocketTCP SocketTCP::createNonBlockOrDie(const InetAddr& addr) noexcept
{
    return createRaw(addr, SockFlags::NonBlocking | SockFlags::CloseOnExec);
}

SocketTCP SocketTCP::attach(const SocketType fd) noexcept
{
    if (SOCK_STREAM != detail::getSocketType(fd))
        return SocketTCP();

    return SocketTCP(fd, true);
}

SocketTCP SocketTCP::borrow(const SocketType fd) noexcept
{
    if (SOCK_STREAM != detail::getSocketType(fd))
        return SocketTCP();

    return SocketTCP(fd, false);
}



SocketTCP::SocketTCP() noexcept { }

SocketTCP::SocketTCP(SocketType fd, bool owns) noexcept
    : sockfd_(fd)
    , owns_(owns)
{ }

SocketTCP::~SocketTCP()
{
    close();
}

SocketTCP::SocketTCP(SocketTCP&& other) noexcept
{
    close();

    sockfd_ = other.sockfd_;
    owns_ = other.owns_;
    other.sockfd_ = g_SocketTypeEmpty;
    other.owns_ = false;
}

SocketTCP& SocketTCP::operator=(SocketTCP&& other) noexcept
{
    if (this == &other)
        return *this;

    close();

    sockfd_ = other.sockfd_;
    owns_ = other.owns_;
    other.sockfd_ = g_SocketTypeEmpty;
    other.owns_ = false;
    return *this;
}



bool SocketTCP::isValid() const noexcept
{
    return g_SocketTypeEmpty != sockfd_;
}

bool SocketTCP::isOwns() const noexcept
{
    return owns_;
}

SocketType SocketTCP::getfd() const noexcept
{
    return sockfd_;
}

InetAddr SocketTCP::getLocalAddr() const noexcept
{
    detail::sockaddr addr;
    detail::zeroMemory(&addr, sizeof(addr));
    if (!detail::getsockname(sockfd_, addr))
        detail::sockaddr_cast<detail::sockaddr, sockaddr>(&addr)->sa_family = AF_UNSPEC;

    return InetAddr(addr);
}

InetAddr SocketTCP::getPeerAddr() const noexcept
{
    detail::sockaddr addr;
    detail::zeroMemory(&addr, sizeof(addr));
    if (!detail::getpeername(sockfd_, addr))
        detail::sockaddr_cast<detail::sockaddr, sockaddr>(&addr)->sa_family = AF_UNSPEC;

    return InetAddr(addr);
}



ssize_t  SocketTCP::recv(char* buf, size_t len) noexcept
{
    return detail::recv(sockfd_, buf, len);
}

ssize_t  SocketTCP::send(const char* buf, size_t len) noexcept
{
    return detail::send(sockfd_, buf, len);
}

bool SocketTCP::bind(const InetAddr& addr) noexcept
{
    if (!isValid() || !detail::bind(sockfd_, addr.getSockaddr()))
        return false;

    return true;
}

bool SocketTCP::listen(int num) noexcept
{
    if (!isValid() || !detail::listen(sockfd_, num))
        return false;

    return true;
}

SocketTCP SocketTCP::accept(InetAddr& addr, SockFlags flags) noexcept
{
    detail::sockaddr temp;
    detail::zeroMemory(&temp, sizeof(temp));
    SocketType sockfd = detail::accept(sockfd_, temp, static_cast<int>(flags));
    addr = InetAddr(temp);
    return SocketTCP::attach(sockfd);
}

SocketTCP SocketTCP::acceptNonBlockOrDie(InetAddr &addr) noexcept
{
    return accept(addr, SockFlags::NonBlocking | SockFlags::CloseOnExec);
}

bool SocketTCP::connect(const InetAddr &addr) noexcept
{
    if (!isValid() || !detail::connect(sockfd_, addr.getSockaddr()))
        return false;

    return true;
}

bool SocketTCP::shutdownWrite() noexcept
{
    if (!isValid() || !detail::shutdownWrite(sockfd_))
        return false;

    return true;
}

bool SocketTCP::shutdownRead() noexcept
{
    if (!isValid() || !detail::shutdownRead(sockfd_))
        return false;

    return true;
}

bool SocketTCP::close() noexcept
{
    if (!isOwns() || !isValid() || -1 == qinmo::net::detail::close(sockfd_))
        return false;

    sockfd_ = g_SocketTypeEmpty;
    owns_ = false;
    return true;
}



bool SocketTCP::setTcpNoDelay(bool enable) noexcept
{
    return detail::setTcpNoDelay(sockfd_, enable);
}

bool SocketTCP::setReusePort(bool enable) noexcept
{
    return detail::setAddrReuse(sockfd_, enable);
}

bool SocketTCP::setReuseAddr(bool enable) noexcept
{
    return detail::setAddrReuse(sockfd_, enable);
}

bool SocketTCP::setKeepAlive(bool enable) noexcept
{
    return detail::setKeepAlive(sockfd_, enable);
}

}