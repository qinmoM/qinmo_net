#include <qinmo/net.h>

int main()
{
    using namespace qinmo::net;
    InetAddr addr;
    addr.setIP("192.168.139.90");
    addr.setPort(7129);
    http::Server server(addr, 1);

    // define route rules
    enum class RouteType
    {
        None,
        Specify
    };
    http::RouteRules<RouteType> rules(RouteType::None);
    rules.add(http::Method::Get, "/api/{id}", RouteType::Specify);

    // handle contexts of routeResult
    Contexts<http::RouteResult<RouteType>> routes;
    server.setConnectFunc(
        [&routes](http::Context& context)
        {
            routes.add(context.conConnection());
        });
    server.setDisconnectFunc(
        [&routes](http::Context& context)
        {
            routes.release(context.conConnection());
        });
    server.setHeadersFunc(
        [&routes, &rules](http::Context& context)
        {
            routes.getContext(context.conConnection()) = rules.match(context.reqMethod(), context.reqPath());
        });

    // acquire route
    server.setCompleteFunc(
        [&routes](http::Context& context)
        {
            auto route = routes.getContext(context.conConnection());
            if (!route.isMatched())
            {
                context.resSetStateCode(http::StateCode::Code400);
                context.resSetStateMessage("bad request");
                context.resEnd();
                return;
            }

            switch (route.getRoute())
            {
                case RouteType::None:
                {
                    // ...
                }
                case RouteType::Specify:
                {
                    qinmo::Optional<std::string> id = route.getParam("id");
                    // ...
                }
            }
            context.resEnd();
        });

    server.start();
    EventLoop::run(); // EventLoop::instance().loop(); // server.getLoop().loop();

    return 0;
}