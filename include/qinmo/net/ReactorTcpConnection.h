#pragma once

#include "TcpConnect.h"
#include "EventLoopThreadPool.h"
#include "PacketBuffer.h"
#include "Channel.h"
#include "TimerID.h"
#include <set>

/// @namespace qinmo
namespace qinmo
{
/// @namespace qinmp::net
namespace net
{

class ReactorTcpConnection;
namespace detail
{
class ReactorTcpClientCore;
} // namespace detail



using RTcpConnPtr = std::shared_ptr<ReactorTcpConnection>;
using CRTcpConnPtr = std::shared_ptr<const ReactorTcpConnection>;

/// @brief connecting callback
using TimerConnFunc = std::function<void(const RTcpConnPtr&)>;
/// @brief connecting callback
using ConnectFunc = std::function<void(const RTcpConnPtr&)>;
/// @brief disconnection callback
using DisconnectFunc = std::function<void(const RTcpConnPtr&)>;
/// @brief send complete callback
using WriteCompleteFunc = std::function<void(const RTcpConnPtr&)>;
/// @brief new message callback
using MessageFunc = std::function<void(const RTcpConnPtr&, PacketBuffer&, Timestamp)>;
/// @brief send buffer full callback
using HighWaterMarkFunc = std::function<void(const RTcpConnPtr&, std::size_t)>;
/// @brief peer shutdown connection
using PeerShutdownFunc = std::function<void(const RTcpConnPtr&)>;

/// @brief close callback
/// @warning for intarnal use only, do NOT use it from outside the library
using CloseFunc = std::function<void()>;



// default event function
namespace detail
{
void defaultFuncConn(const RTcpConnPtr& conn);
void defaultFuncMessage(const RTcpConnPtr& conn, PacketBuffer& input, Timestamp);
void defaultFuncWater(const RTcpConnPtr& conn, std::size_t);
void defaultFuncClose();
} // namespace detail



class ReactorTcpConnection
    // Inherit this template class  when  needing to create shared_ptr via 'this' pointer inside the class
    : public std::enable_shared_from_this<ReactorTcpConnection>
{
public:
    /// @param isKeepWriting when peer shutdown: true to keep `WriteCompleteFunc` avaliable, false to close connection directly
    /// @note you must be manually call shutdown in`PeerShutdownFunc`, or shutdown in `WriteCompleteFunc` that triggered by send
    ReactorTcpConnection(EventLoop& loop, TcpConnect&& sock, const InetAddr& localAddr, const InetAddr& peerAddr, bool isKeepWriting = false);
    ~ReactorTcpConnection();

    ReactorTcpConnection(const ReactorTcpConnection&) = delete;
    ReactorTcpConnection& operator=(const ReactorTcpConnection&) = delete;

    ReactorTcpConnection(ReactorTcpConnection&&) = delete;
    ReactorTcpConnection& operator=(ReactorTcpConnection&&) = delete;

public:
    int getfd() const noexcept;
    bool getIsConnect() const noexcept;
    /// @return always return true after the peer shutdown
    bool getIsPeerShutdown() const noexcept;
    EventLoop& getLoop() noexcept;
    const EventLoop& getLoop() const noexcept;
    InetAddr getLocalAddr() const noexcept;
    InetAddr getPeerAddr() const noexcept;

    void connectEstablished();
    void connectDestroyed();

    TimerID timerAt(Timestamp timestamp, TimerConnFunc func);
    TimerID timerAfter(double seconds, TimerConnFunc func);
    TimerID timerRepeatAt(Timestamp timestamp, double intervalSeconds, TimerConnFunc func);
    TimerID timerRepeatAfter(double beginSeconds, double intervalSeconds, TimerConnFunc func);
    void timerCancel(TimerID id);

    /// @note you can send empty string to trigger `WriteCompleteFunc` asynchronously
    void send(const std::string& str);
    void send(const PacketBuffer& buf);

    void setTcpNoDelay(bool enable);
    /// @note do nothing when in write event, exit on completion
    void shutdown();
    void close();

    void setConnectFunc(const ConnectFunc& f);
    void setDisconnectFunc(const DisconnectFunc& f);
    void setWriteCompleteFunc(const WriteCompleteFunc& f);
    void setMessageFunc(const MessageFunc& f);
    void setHighWaterMarkFunc(std::size_t waterMark, const HighWaterMarkFunc& f);
    void setPeerShutdownFunc(const PeerShutdownFunc& f);
    /// @warning internal use only
    void setCloseFunc(const CloseFunc& f);

private:
    enum class RTcpConnState : char
    {
        Disconnected = 0,
        Connecting,
        Connected,
        Disconnecting       // when local shutdown
    };

    qinmo::StringView getStateStr() const;
    void sendInLoop(qinmo::StringView sv);

    void handleRead(Timestamp time);
    void handleWrite();
    void handleClose();
    void handleError();

    friend class detail::ReactorTcpClientCore;

private:
    EventLoop& loop_;
    RTcpConnState state_;
    bool isPeerShutdown_;
    bool isKeepWriting_;

    TcpConnect sock_;
    Channel channel_;
    InetAddr localAddr_;
    InetAddr peerAddr_;

    ConnectFunc connectFunc_;
    DisconnectFunc disconnectFunc_;
    MessageFunc messageFunc_;
    WriteCompleteFunc writeCompleteFunc_;
    HighWaterMarkFunc highWaterMarkFunc_;
    CloseFunc closeFunc_;
    PeerShutdownFunc peerShutdownFunc_;
    std::size_t waterMark_;

    PacketBuffer inputBuffer_;
    PacketBuffer outputBuffer_;

    std::set<TimerID> timers_;

};

} // namespace net
} // namespace qinmo