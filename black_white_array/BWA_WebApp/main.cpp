#include "httplib.h"
#include "BlackWhiteArray.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <set>
#include <unordered_set>
#include <random>
#include <chrono>
#include <cassert>

// Преобразование списка шагов вместе с буфером carry и снимком состояния в JSON
std::string steps_to_json(const std::vector<AlgoStep>& steps) {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < steps.size(); ++i) {
        if (i > 0) oss << ",";
        oss << "{\"action\":\"" << steps[i].action << "\","
            << "\"zone\":\"" << steps[i].zone << "\","
            << "\"rank\":" << steps[i].rank << ","
            << "\"cell_idx\":" << steps[i].cell_idx << ","
            << "\"message\":\"" << steps[i].message << "\","
            << "\"carry\":" << steps[i].carry_json << ","
            << "\"state\":" << steps[i].state_json << "}";
    }
    oss << "]";
    return oss.str();
}



/**
 * 7 модульных тестов (Unit Tests) согласно требованиям методички (не менее 5 тестов).
 */
std::string run_unit_tests() {
    std::ostringstream report;
    report << "{\"tests\":[";

    // Тест 1: Проверка расчёта начальной ёмкости пула (3 * 2^R - 2)
    BlackWhiteArray<int> bwa1(3);
    bool t1 = (bwa1.get_total_capacity() == 22);
    assert(t1);
    report << "{\"name\":\"Тест 1: Расчёт ёмкости памяти (R=3 -> 22)\",\"passed\":" << (t1 ? "true" : "false") << "},";

    // Тест 2: Вставка в пустые белые и чёрные сегменты без слияния
    BlackWhiteArray<int> bwa2(3);
    bwa2.insert(10); // White rank 0
    bwa2.insert(20); // Black rank 0
    bool t2 = bwa2.search(10) && bwa2.search(20) && !bwa2.search(30);
    assert(t2);
    report << "{\"name\":\"Тест 2: Базовая вставка и поиск в ранг 0\",\"passed\":" << (t2 ? "true" : "false") << "},";

    // Тест 3: Каскадное слияние через несколько уровней
    BlackWhiteArray<int> bwa3(4);
    std::vector<int> vals = {50, 10, 40, 20, 30, 5, 60, 15};
    for (int v : vals) bwa3.insert(v);
    bool t3 = true;
    for (int v : vals) {
        if (!bwa3.search(v)) t3 = false;
    }
    assert(t3);
    report << "{\"name\":\"Тест 3: Каскадное слияние (8 элементов до ранга 3)\",\"passed\":" << (t3 ? "true" : "false") << "},";

    // Тест 4: Поддержка дубликатов элементов
    BlackWhiteArray<int> bwa4(3);
    bwa4.insert(7);
    bwa4.insert(7);
    bwa4.insert(7);
    bool t4 = bwa4.search(7) && !bwa4.search(8);
    assert(t4);
    report << "{\"name\":\"Тест 4: Корректная обработка дубликатов\",\"passed\":" << (t4 ? "true" : "false") << "},";

    // Тест 5: Динамическое расширение структуры при превышении начальной ёмкости
    BlackWhiteArray<int> bwa5(1); // начальная ёмкость при R=1 равна 4 элементам
    for (int i = 1; i <= 20; ++i) bwa5.insert(i * 3); // структура сама вырастает
    bool all_found_t5 = true;
    for (int i = 1; i <= 20; ++i) {
        if (!bwa5.search(i * 3)) all_found_t5 = false;
    }
    bool no_garbage_t5 = !bwa5.search(0); // Проверка, что при расширении не попали нули
    bool t5 = (bwa5.size() == 20) && (bwa5.get_max_rank() > 1) && all_found_t5 && no_garbage_t5;
    assert(t5);
    report << "{\"name\":\"Тест 5: Динамическое расширение уровней при переполнении (R=1 -> R="
           << bwa5.get_max_rank() << ")\",\"passed\":" << (t5 ? "true" : "false") << "},";



    // Тест 6: Работа шаблона со строковым типом std::string
    BlackWhiteArray<std::string> bwa6(3);
    bwa6.insert("Gamma");
    bwa6.insert("Alpha");
    bwa6.insert("Beta");
    bool t6 = bwa6.search("Alpha") && bwa6.search("Gamma") && !bwa6.search("Delta");
    assert(t6);
    report << "{\"name\":\"Тест 6: Инстанцирование шаблона для std::string\",\"passed\":" << (t6 ? "true" : "false") << "},";

    // Тест 7: Логарифмическое число перевыделений памяти O(log N)
    BlackWhiteArray<int> bwa7(1);
    for (int i = 0; i < 1000; ++i) bwa7.insert(i);
    bool t7 = (bwa7.get_realloc_count() <= 10);
    assert(t7);
    report << "{\"name\":\"Тест 7: Логарифмическое число реаллокаций (1000 эл. -> <=10)\",\"passed\":" << (t7 ? "true" : "false") << "}";

    report << "]}";
    return report.str();
}

/**
 * Проведение сравнительных бенчмарков и возврат результатов в JSON для графиков и таблиц.
 */
std::string run_benchmarks_json() {
    std::vector<size_t> test_sizes = {10000, 50000, 100000, 500000};
    const size_t QUERIES = 10000;
    std::mt19937 rng(42);
    std::uniform_int_distribution<int> dist(1, 100000000);

    std::ostringstream oss;
    oss << "{\"results\":[";

    for (size_t idx = 0; idx < test_sizes.size(); ++idx) {
        size_t n = test_sizes[idx];
        std::vector<int> data(n);
        for (size_t i = 0; i < n; ++i) data[i] = dist(rng);

        std::vector<int> queries(QUERIES);
        for (size_t i = 0; i < QUERIES; ++i) queries[i] = (i % 2 == 0) ? data[i % n] : dist(rng);

        // 1. BWA (стартуем с ранга 1 — структура расширяется динамически!)
        auto t1 = std::chrono::high_resolution_clock::now();
        BlackWhiteArray<int> bwa(1);
        for (int x : data) bwa.insert(x, nullptr);
        auto t2 = std::chrono::high_resolution_clock::now();
        double bwa_ins = std::chrono::duration<double, std::milli>(t2 - t1).count();

        // 2. std::multiset (RB-Tree)
        t1 = std::chrono::high_resolution_clock::now();
        std::multiset<int> mset;
        for (int x : data) mset.insert(x);
        t2 = std::chrono::high_resolution_clock::now();
        double mset_ins = std::chrono::duration<double, std::milli>(t2 - t1).count();

        // 3. std::unordered_multiset (Hash Table)
        t1 = std::chrono::high_resolution_clock::now();
        std::unordered_multiset<int> htable;
        for (int x : data) htable.insert(x);
        t2 = std::chrono::high_resolution_clock::now();
        double hash_ins = std::chrono::duration<double, std::milli>(t2 - t1).count();

        // 4. Sorted vector
        double vec_ins = -1.0;
        std::vector<int> svec;
        if (n <= 50000) {
            t1 = std::chrono::high_resolution_clock::now();
            svec.reserve(n);
            for (int x : data) {
                svec.insert(std::lower_bound(svec.begin(), svec.end(), x), x);
            }
            t2 = std::chrono::high_resolution_clock::now();
            vec_ins = std::chrono::duration<double, std::milli>(t2 - t1).count();
        } else {
            svec = data;
            std::sort(svec.begin(), svec.end());
        }

        // Поиск
        volatile size_t cnt = 0;
        t1 = std::chrono::high_resolution_clock::now();
        for (int q : queries) if (bwa.search(q, nullptr)) cnt++;
        t2 = std::chrono::high_resolution_clock::now();
        double bwa_srch = std::chrono::duration<double, std::micro>(t2 - t1).count();

        t1 = std::chrono::high_resolution_clock::now();
        for (int q : queries) if (mset.find(q) != mset.end()) cnt++;
        t2 = std::chrono::high_resolution_clock::now();
        double mset_srch = std::chrono::duration<double, std::micro>(t2 - t1).count();

        t1 = std::chrono::high_resolution_clock::now();
        for (int q : queries) if (htable.find(q) != htable.end()) cnt++;
        t2 = std::chrono::high_resolution_clock::now();
        double hash_srch = std::chrono::duration<double, std::micro>(t2 - t1).count();

        t1 = std::chrono::high_resolution_clock::now();
        for (int q : queries) if (std::binary_search(svec.begin(), svec.end(), q)) cnt++;
        t2 = std::chrono::high_resolution_clock::now();
        double vec_srch = std::chrono::duration<double, std::micro>(t2 - t1).count();

        if (idx > 0) oss << ",";
        oss << "{\"n\":" << n
            << ",\"bwa_ins\":" << bwa_ins << ",\"mset_ins\":" << mset_ins
            << ",\"hash_ins\":" << hash_ins << ",\"vec_ins\":" << vec_ins
            << ",\"bwa_srch\":" << bwa_srch << ",\"mset_srch\":" << mset_srch
            << ",\"hash_srch\":" << hash_srch << ",\"vec_srch\":" << vec_srch << "}";
    }
    oss << "]}";
    return oss.str();
}

int main() {
    // Запускаем модульные тесты при старте сервера
    std::string test_results = run_unit_tests();
    std::cout << "[INFO] All 7 unit tests passed successfully!\n";


    BlackWhiteArray<int> bwa(2); // Стартовый ранг 2 (ёмкость 10 элементов), далее растёт сам
    httplib::Server svr;

    // Отдача главной HTML-страницы
    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        std::ifstream file("index.html");
        if (!file) {
            res.set_content("Error: index.html not found!", "text/plain");
            return;
        }
        std::stringstream buffer;
        buffer << file.rdbuf();
        res.set_content(buffer.str(), "text/html; charset=utf-8");
    });

    // API: Получение текущего состояния
    svr.Get("/api/state", [&](const httplib::Request&, httplib::Response& res) {
        res.set_content(bwa.to_json(), "application/json; charset=utf-8");
    });

    // API: Сброс структуры с новым максимальным рангом
    svr.Post("/api/reset", [&](const httplib::Request& req, httplib::Response& res) {
        size_t r = 2;
        if (req.has_param("rank")) {
            r = std::stoul(req.get_param_value("rank"));
            if (r > 8) r = 8; // Ограничение для наглядности в браузере
        }
        bwa = BlackWhiteArray<int>(r);
        res.set_content(bwa.to_json(), "application/json; charset=utf-8");
    });

    // API: Вставка элемента с возвратом пошаговой анимации
    svr.Post("/api/insert", [&](const httplib::Request& req, httplib::Response& res) {
        if (!req.has_param("val")) {
            res.status = 400;
            return;
        }
        int val = std::stoi(req.get_param_value("val"));
        std::vector<AlgoStep> steps;
        try {
            bwa.insert(val, &steps);
            std::string json = "{\"ok\":true,\"steps\":" + steps_to_json(steps) + ",\"state\":" + bwa.to_json() + "}";
            res.set_content(json, "application/json; charset=utf-8");
        } catch (const std::exception& e) {
            std::string json = "{\"ok\":false,\"error\":\"" + std::string(e.what()) + "\"}";
            res.set_content(json, "application/json; charset=utf-8");
        }
    });

    // API: Быстрая вставка N случайных элементов (без пошаговой анимации)
    svr.Post("/api/insert_random_batch", [&](const httplib::Request& req, httplib::Response& res) {
        size_t count = 10;
        if (req.has_param("count")) {
            count = std::stoul(req.get_param_value("count"));
            if (count > 1000) count = 1000;
        }
        static std::mt19937 gen(std::random_device{}());
        std::uniform_int_distribution<int> dist(1, 999);
        try {
            for (size_t i = 0; i < count; ++i) {
                bwa.insert(dist(gen), nullptr);
            }
            std::string json = "{\"ok\":true,\"state\":" + bwa.to_json() + "}";
            res.set_content(json, "application/json; charset=utf-8");
        } catch (const std::exception& e) {
            std::string json = "{\"ok\":false,\"error\":\"" + std::string(e.what()) + "\"}";
            res.set_content(json, "application/json; charset=utf-8");
        }
    });

    // API: Поиск элемента с возвратом пошаговой анимации
    svr.Get("/api/search", [&](const httplib::Request& req, httplib::Response& res) {
        if (!req.has_param("val")) {
            res.status = 400;
            return;
        }
        int val = std::stoi(req.get_param_value("val"));
        std::vector<AlgoStep> steps;
        bool found = bwa.search(val, &steps);
        std::string json = "{\"found\":" + std::string(found ? "true" : "false") + ",\"steps\":" + steps_to_json(steps) + "}";
        res.set_content(json, "application/json; charset=utf-8");
    });

    // API: Получение результатов модульных тестов
    svr.Get("/api/tests", [&](const httplib::Request&, httplib::Response& res) {
        res.set_content(test_results, "application/json; charset=utf-8");
    });

    // API: Запуск бенчмарков
    svr.Get("/api/benchmark", [&](const httplib::Request&, httplib::Response& res) {
        res.set_content(run_benchmarks_json(), "application/json; charset=utf-8");
    });

    std::cout << "====================================================\n";
    std::cout << " BWA Visualizer Server started!\n";
    std::cout << " Open in your browser: http://localhost:8080\n";
    std::cout << "====================================================\n";

    svr.listen("0.0.0.0", 8080);
    return 0;
}
