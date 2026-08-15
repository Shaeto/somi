Autobahn-C++
========

Модифицированная под требования СОМИ библиотека autobahn-cpp https://github.com/crossbario/autobahn-cpp
 предназначенная для реализации компонентов клиента протокола WAMP, смотри http://wamp-proto.org/

Список изменений:
 - транспортный класс wamp_websocketpp_websocket_transport на основе WebsocketPP 
    замещён новым wamp_beast_websocket_transport на основе Boost::Beast
