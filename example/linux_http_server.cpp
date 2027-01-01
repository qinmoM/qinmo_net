/**
 * this is a example of static web pages
 */

#include <qinmo/net.h>
#include <fstream>

int main()
{
    using namespace qinmo::net;
    InetAddr addr;
    addr.setIP("192.168.181.90");
    addr.setPort(7129);

    http::Server server(addr, 1);
    server.setCompleteFunc(
        [](http::Context& context)
        {
            context.resSetChunked();
            context.resSetHeader("Content-Type", "text/html; charset=utf-8");

            std::string str;
            std::string path = context.reqPath();
            std::ifstream fs("../res" + (path == "/" ? "/index.html" : path), std::ios::in);
            if (!fs.is_open())
            {
                str = "hello world\n你好世界";
            }
            else
            {
                fs.seekg(0, std::ios::end);
                std::size_t len = fs.tellg();
                fs.seekg(0, std::ios::beg);
                str.resize(len);
                fs.read(str.data(), str.size());
                if (!fs && !fs.eof())
                    str = "hello\n你好";
            }
    
            context.resSend(str);
            context.resEnd();
        }
    );

    server.start();
    EventLoop::run(); // EventLoop::instance().loop(); // server.getLoop().loop();

    return 0;
}