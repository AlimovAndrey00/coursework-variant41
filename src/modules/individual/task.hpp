#pragma once
// ============================================================================
// МОДУЛЬ INDIVIDUAL: каркас роута.
// Не содержит математики — только вызовы функций варианта.
// ============================================================================

#include <string>
#include "../../lib/httplib.h"
#include "../../database.hpp"
#include "../../json.hpp"
#include "../../routes/auth.hpp"

// ────────────────────────────────────────────────────────────────────────────
// ПОДКЛЮЧИТЕ СВОЙ ВАРИАНТ ЗДЕСЬ (замените одну строку).
// ────────────────────────────────────────────────────────────────────────────
#include "variant_mine.hpp"
#include "tests.hpp"

namespace Individual {
    using namespace std;
    using namespace httplib;

    inline void init_routes(Server& svr) {

        // ─── POST /works/calc-individual ────────────────────────────────────
        svr.Post("/api/v1.1/works/calc-individual", [](const Request& req, Response& res) {
            string role, name;
            int uid = Auth::auth(req, role, name);
            if (!uid) { res.status = 401; return; }

            auto in = TaskVariant::parse(req.body);

            string err = TaskVariant::validate(in);
            if (!err.empty()) {
                JObj o; o.str("error", err);
                res.status = 400;
                res.set_content(o.str(), "application/json");
                write_log("VALIDATION", "Variant 41: " + err);
                return;
            }

            auto out = TaskVariant::calculate(in);
            string result = TaskVariant::to_json(out);

            if (!db_run("INSERT INTO works (user_id,datetime,input_json,result_json) "
                        "VALUES (?,?,?,?);", {to_string(uid), now_iso(), req.body, result})) {
                res.status = 500;
                res.set_content("{\"error\":\"could not save calculation\"}", "application/json");
                return;
            }
            res.set_content(result, "application/json");
        });

        // ─── GET /works/history-individual ──────────────────────────────────
        svr.Get("/api/v1.1/works/history-individual", [](const Request& req, Response& res) {
            string role, name;
            int uid = Auth::auth(req, role, name);
            if (!uid) { res.status = 401; return; }

            int limit = MAX_HISTORY_LIMIT;
            if (req.has_param("limit")) {
                try { limit = max(1, min(stoi(req.get_param_value("limit")), limit)); }
                catch (...) {}
            }

            JArr arr;
            for (auto& r : db_all(
                "SELECT id,datetime,input_json,result_json FROM works "
                "WHERE user_id=? AND input_json LIKE ? "
                "ORDER BY id DESC LIMIT ?;",
                {to_string(uid), "%\"lower_bound\"%", to_string(limit)})) {
                JObj o;
                o.int_("id", stoll(r[0]));
                o.str("datetime", r[1]);
                o.raw("input", r[2]);
                o.raw("result", r[3]);
                arr.add(o.str());
            }
            res.set_content(arr.str(), "application/json");
        });

        svr.Get("/api/v1.1/admin/run-tests-individual", [](const Request& req, Response& res) {
            string role, name;
            if (!Auth::auth(req, role, name)) { res.status = 401; return; }
            if (!Auth::admin(role)) { res.status = 403; return; }
            const auto results = TaskVariantTests::run_all();
            JArr cases;
            int passed = 0;
            for (size_t i = 0; i < results.size(); ++i) {
                if (results[i].second) ++passed;
                JObj item;
                item.int_("tc_id", static_cast<long long>(i + 1));
                item.str("name", results[i].first);
                item.str("status", results[i].second ? "PASSED" : "FAILED");
                cases.add(item.str());
            }
            JObj report;
            report.str("status", passed == static_cast<int>(results.size()) ? "success" : "failed");
            report.int_("total_tests", static_cast<long long>(results.size()));
            report.int_("passed", passed);
            report.int_("failed", static_cast<long long>(results.size()) - passed);
            report.raw("test_cases", cases.str());
            res.set_content(report.str(), "application/json");
        });
    }
}