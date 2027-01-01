#include <qinmo/net.h>

int main()
{
    qinmo::net::InetAddr addr;
    addr.setIP("192.168.139.90");
    addr.setPort(7129);

    qinmo::net::Contexts<int> fds;
    // you can make multiple contexts at the same time
    // qinmo::net::Contexts<...> other;

    qinmo::net::TcpServer server(addr);
    server.setConnectFunc(
        [&fds](const qinmo::net::RTcpConnPtr& conn) -> void
        {
            qinmo::println(conn->getPeerAddr().getIP(), ":", conn->getPeerAddr().getPort(), " connect.");
            fds.add(conn, conn->getfd());
            // other.add(...);
        });
    server.setDisconnectFunc(
        [&fds](const qinmo::net::RTcpConnPtr& conn) -> void
        {
            qinmo::println(conn->getPeerAddr().getIP(), ":", conn->getPeerAddr().getPort(), " disconnect.");
            fds.release(conn);
            // other.release(...);
        });
    server.setMessageFunc(
        [&fds](const qinmo::net::RTcpConnPtr& conn, qinmo::net::PacketBuffer& buffer, qinmo::Timestamp) -> void
        {
            std::string str;
            buffer.retrieveAll(str);
            qinmo::println("fd:", fds.getContext(conn), " -- ", str);
        });

    server.start();
    qinmo::net::EventLoop::run(); // qinmo::net::EventLoop::instance().loop(); // server.getLoop().loop();

    return 0;
}