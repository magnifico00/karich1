#pragma once
// ============================================================================
// REST-сервер: точка входа.
// ============================================================================

#include "lib/httplib.h"
#include "json.hpp"
#include "crypto.hpp"
#include "database.hpp"
#include "routes/auth.hpp"
#include "routes/public.hpp"
#include "modules/example/stats.hpp"
#include "modules/individual/task.hpp"


#include <iostream>
#include <exception>

inline bool configure_server(httplib::Server& svr) {
    // ---- 2. Создаём сервер ----

    // Четыре рабочих потока достаточно для локальной учебной демонстрации.
    svr.new_task_queue = [] { return new httplib::ThreadPool(4); };
    if (!svr.set_mount_point("/", "./frontend")) {
        std::cerr << "Open the project directory before starting the server.\n";
        return false;
    }

    // ---- 3. Ограничение размера тела запроса ----
    svr.set_payload_max_length(1024 * 1024);

    // ---- 4. Логирование запросов ----
    svr.set_logger([](const httplib::Request& req, const httplib::Response& res) {
        std::cout << "[" << req.method << "] " << req.path
                  << " -> " << res.status << std::endl;
    });

    // ---- 5. Единый формат ошибок ----
    svr.set_error_handler([](const httplib::Request& req, httplib::Response& res) {
        if (!res.body.empty()) return;
        JObj o;
        o.int_("status", res.status);
        o.str("error", "Request failed");
        o.str("path", req.path);
        res.set_content(o.str(), "application/json");
    });

    // ---- 6. Перехват исключений ----
    svr.set_exception_handler(
        [](const httplib::Request&, httplib::Response& res, std::exception_ptr ep) {
            std::string msg = "unknown";
            try { std::rethrow_exception(ep); }
            catch (const std::exception& e) { msg = e.what(); }
            catch (...) {}
            JObj o;
            o.str("error", "Internal error");
            o.str("detail", msg);
            res.status = 500;
            res.set_content(o.str(), "application/json");
        });

    // ---- 7. CORS ----
    svr.set_pre_routing_handler([](const httplib::Request&, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET,POST,PUT,DELETE,OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Authorization,Content-Type");
        return httplib::Server::HandlerResponse::Unhandled;
    });

   svr.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        res.status = 204;
    });    

    // ---- 8. Healthcheck ----
    svr.Get("/health", [](const httplib::Request&, httplib::Response& res) {
        JObj o;
        o.str("status", "ok");
        res.set_content(o.str(), "application/json");
    });

    // ---- 9. Роуты ----
    Auth::init_routes(svr);
    Public::init_routes(svr);
    Example::init_routes(svr);      
    Individual::init_routes(svr);    

    return true;
}
