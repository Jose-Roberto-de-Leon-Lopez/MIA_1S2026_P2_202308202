#include "external/crow_all.h"
#include "include/Analyzer.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>

static std::string readFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) return "";
    std::ostringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

struct CORSMiddleware {
    struct context {};

    void before_handle(crow::request& req, crow::response& res, context&) {
        res.set_header("Access-Control-Allow-Origin",  "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        if (req.method == crow::HTTPMethod::OPTIONS) {
            res.code = 200;
            res.end();
        }
    }

    void after_handle(crow::request&, crow::response& res, context&) {
        res.set_header("Access-Control-Allow-Origin",  "*");
        res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
    }
};

int main(int argc, char* argv[]) {

    std::filesystem::path exeDir = std::filesystem::canonical(argv[0]).parent_path();
    std::filesystem::path projectRoot = exeDir.parent_path().parent_path();
    std::string frontendPath = (projectRoot / "frontend" / "index.html").string();

    crow::App<CORSMiddleware> app;

    CROW_ROUTE(app, "/")
        .methods(crow::HTTPMethod::GET)
        ([frontendPath](const crow::request&) {
            crow::response res;
            std::string html = readFile(frontendPath);
            if (html.empty()) {
                res.code = 500;
                res.body = "Error: no se encontro " + frontendPath;
                return res;
            }
            res.set_header("Content-Type", "text/html; charset=utf-8");
            res.body = html;
            return res;
        });

    CROW_ROUTE(app, "/analizar")
        .methods(crow::HTTPMethod::POST)
        ([](const crow::request& req) {
            crow::response res;
            res.set_header("Content-Type", "application/json");

            auto body = crow::json::load(req.body);
            if (!body) {
                res.code = 400;
                res.body = "{\"output\":\"Error: JSON invalido\"}";
                return res;
            }

            std::string comando = body["comando"].s();
            std::string output  = Analyzer::Analyze(comando);

            std::string escaped;
            for (char c : output) {
                if      (c == '"')  escaped += "\\\"";
                else if (c == '\\') escaped += "\\\\";
                else if (c == '\n') escaped += "\\n";
                else escaped += c;
            }

            res.body = "{\"output\":\"" + escaped + "\"}";
            return res;
        });

    std::cout << "========================================\n";
    std::cout << "  C++Disk Backend - Proyecto 1 MIA\n";
    std::cout << "  Servidor en http://localhost:18080\n";
    std::cout << "========================================\n";
    app.port(18080).multithreaded().run();
    return 0;
}