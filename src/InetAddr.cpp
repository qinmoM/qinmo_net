#include "qinmo/net/InetAddr.h"

/// @namespace qinmo::net
namespace qinmo::net
{

InetAddr::InetAddr(bool isIPv4) noexcept
{
    detail::zeroMemory(&addr_, sizeof(addr_));

    if (isIPv4)
        addr_.addr4_.sin_family = AF_INET;
    else
        addr_.addr6_.sin6_family = AF_INET6;
}

InetAddr::InetAddr(const detail::sockaddr& addr) noexcept
{
    detail::zeroMemory(&addr_, sizeof(addr_));

    if (detail::sockaddr_cast<const detail::sockaddr, const sockaddr>(&addr)->sa_family != AF_INET && detail::sockaddr_cast<const detail::sockaddr, const sockaddr>(&addr)->sa_family != AF_INET6)
    {
        addr_.addr4_.sin_family = AF_UNSPEC;
        return;
    }

    const detail::sockaddr* p = &addr;
    if (detail::sockaddr_cast<const detail::sockaddr, const sockaddr>(&addr)->sa_family == AF_INET)
    {
        const detail::sockaddr_in* addr4 = detail::sockaddr_cast<const detail::sockaddr, const detail::sockaddr_in>(p);
        addr_.addr4_.sin_family = AF_INET;
        addr_.addr4_.sin_port = addr4->sin_port;
        addr_.addr4_.sin_addr = addr4->sin_addr;
    }
    else
    {
        const detail::sockaddr_in6* addr6 = detail::sockaddr_cast<const detail::sockaddr, const detail::sockaddr_in6>(p);
        addr_.addr6_.sin6_family = AF_INET6;
        addr_.addr6_.sin6_port = addr6->sin6_port;
        addr_.addr6_.sin6_addr = addr6->sin6_addr;
    }
}

bool InetAddr::isValid() const noexcept
{
    return isIPv4() || isIPv6();
}

bool InetAddr::isIPv4() const noexcept
{
    return AF_INET == addr_.addr4_.sin_family;
}

bool InetAddr::isIPv6() const noexcept
{
    return AF_INET6 == addr_.addr6_.sin6_family;
}

uint16_t InetAddr::getPort() const noexcept
{
    if (isIPv4())
        return detail::netToHost16(addr_.addr4_.sin_port);
    else
        return detail::netToHost16(addr_.addr6_.sin6_port);
}

std::string InetAddr::getIP() const
{
    std::string res;
    if (isIPv4())
        detail::ntop4(addr_.addr4_.sin_addr, res);
    else
        detail::ntop6(addr_.addr6_.sin6_addr, res);

    return res;
}

const detail::sockaddr& InetAddr::getSockaddr() const noexcept
{
    if (isIPv4())
        return *detail::sockaddr_cast<const detail::sockaddr_in, const detail::sockaddr>(&(addr_.addr4_));
    else
        return *detail::sockaddr_cast<const sockaddr_in6, const detail::sockaddr>(&(addr_.addr6_));
}

bool InetAddr::setIP(const std::string& str) noexcept
{
    if (isIPv4())
        return 1 == detail::pton4(str, addr_.addr4_.sin_addr);
    else
        return 1 == detail::pton6(str, addr_.addr6_.sin6_addr);
}

void InetAddr::setPort(uint16_t port) noexcept
{
    if (isIPv4())
        addr_.addr4_.sin_port = detail::hostToNet16(port);
    else
        addr_.addr6_.sin6_port = detail::hostToNet16(port);
}

} // namespace qinmo::net