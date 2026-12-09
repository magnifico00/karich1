#pragma once
#include "../../database.hpp"
#include "../../json.hpp"
#include "../../routes/auth.hpp"
#include "variant_mine.hpp"
#include "variant_tests.hpp"

namespace Individual {
using httplib::Request;
using httplib::Response;
using std::string;

inline void error(Response& res, int code, const string& message) {
    JObj obj;
    obj.str("error", message);
    res.status = code;
    res.set_content(obj.str(), "application/json");
}

inline void init_routes(httplib::Server& svr) {
    svr.Post("/api/v1.1/works/calc-individual", [](const Request& req, Response& res) {
        string role, name;
        int uid = Auth::auth(req, role, name);
        if (!uid) return error(res, 401, "Требуется вход в систему.");
        auto in = TaskVariant::parse(req.body);
        auto message = TaskVariant::validate(in);
        if (!message.empty()) {
            write_log("VALIDATION", message);
            return error(res, 400, message);
        }
        auto result = TaskVariant::to_json(TaskVariant::calculate(in));
        bool saved = db_run("INSERT INTO works "
            "(user_id,datetime,input_json,result_json,module) VALUES (?,?,?,?,'labor63')",
            {std::to_string(uid), now_iso(), req.body, result});
        if (!saved) return error(res, 500, "Ошибка сохранения расчёта.");
        res.set_content(result, "application/json");
    });

    svr.Get("/api/v1.1/works/history-individual", [](const Request& req, Response& res) {
        string role, name;
        int uid = Auth::auth(req, role, name);
        if (!uid) return error(res, 401, "Требуется вход в систему.");
        int limit = MAX_HISTORY_LIMIT;
        if (req.has_param("limit")) {
            auto s = req.get_param_value("limit");
            auto r = std::from_chars(s.data(), s.data() + s.size(), limit);
            if (r.ec != std::errc{} || r.ptr != s.data() + s.size() || limit < 1)
                return error(res, 400, "Параметр limit должен быть положительным целым.");
            limit = std::min(limit, MAX_HISTORY_LIMIT);
        }
        JArr arr;
        for (const auto& row : db_all("SELECT id,datetime,input_json,result_json FROM works "
            "WHERE user_id=? AND module='labor63' ORDER BY id DESC LIMIT ?",
            {std::to_string(uid), std::to_string(limit)})) {
            JObj record;
            record.int_("id", std::stoll(row[0]));
            record.str("datetime", row[1]);
            record.raw("input", row[2]);
            record.raw("result", row[3]);
            arr.add(record.str());
        }
        res.set_content(arr.str(), "application/json");
    });

    svr.Get("/api/v1.1/admin/run-tests-individual", [](const Request& req, Response& res) {
        string role, name;
        if (!Auth::auth(req, role, name)) return error(res, 401, "Требуется вход в систему.");
        if (!Auth::admin(role)) return error(res, 403, "Требуется роль admin или owner.");
        auto tests = VariantTests::run();
        JArr list;
        int passed = 0;
        for (const auto& t : tests) {
            JObj item;
            item.str("id", t.id);
            item.str("name", t.title);
            item.raw("ok", t.ok ? "true" : "false");
            list.add(item.str());
            passed += t.ok;
        }
        JObj report;
        report.int_("passed", passed);
        report.int_("total", tests.size());
        report.raw("tests", list.str());
        res.set_content(report.str(), "application/json");
    });
}
}
