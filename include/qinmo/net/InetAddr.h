/**
 * @brief network address class
 */

#pragma once

#include "detail/Wrapper.h"

/// @namespace qinmo
namespace qinmo
{
/// @namespace qinmp::net
namespace net
{

/**
 * @brief Warpper of sockaddr_in and sockaddr_in6
 */
class InetAddr
{
public:
    explicit InetAddr(bool isIPv4 = true) noexcept;
    explicit InetAddr(const detail::sockaddr& addr) noexcept;

public:
    /// @return return true if it is IPv4 or IPv6
    bool isValid() const noexcept;
    /// @brief get family
    bool isIPv4() const noexcept;
    bool isIPv6() const noexcept;
    /// @brief get port
    /// @return network order
    uint16_t getPort() const noexcept;
    /// @brief get IP address
    std::string getIP() const;
    /// @brief get sockaddr from current address
    const detail::sockaddr& getSockaddr() const noexcept;

    /// @brief set the IP address
    /// @param str dotted decimal notation
    /// @return return true when successful, otherwise false
    bool setIP(const std::string& str) noexcept;
    /// @brief set the port, always succeed
    /// @param port host order, 32 bit
    void setPort(uint16_t port) noexcept;

private:
    detail::sockaddr addr_;

};

} // namespace net
} // namespace qinmo