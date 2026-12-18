/**
 * @file <qinmo/net.h>
 * @brief A Simple Net Library
 * @details This module covers:
 *      business-layer           : ReactorTCPServer & ReactorTCPConnection & http::Server
 *      Low-level                : SocketTCP & SocketUDP
 *      Common non-net utilities : println, StringView, Logger ...
 * 
 * @version 5.6.2
 * @author qinmoM
 * @github https://github.com/qinmoM/qinmo_net
 */
#pragma once



#if defined(__linux__)

#include <qinmo/net/http/Server.h>
#include <qinmo/net/http/Route.h>
#include <qinmo/net/ReactorTcpClient.h>
#include <qinmo/net/EventLoop.h>
#include <qinmo/net/Contexts.h>
#include <qinmo/net/SocketUDP.h>
namespace qinmo::net
{
using TcpConnection = ReactorTcpConnection;
using TcpServer = ReactorTcpServer;
using TcpClient = ReactorTcpClient;
} // namespace qinmo::net

#elif defined(_WIN32)

#include <qinmo/net/TcpListen.h>
#include <qinmo/net/SocketUDP.h>

#else

#error "Platform not supported"

#endif
