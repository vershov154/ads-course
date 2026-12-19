#include "BlackWhiteArray.hpp"
#include <iostream>
#include <vector>
#include <set>
#include <unordered_set>
#include <random>
#include <chrono>
#include <iomanip>

/**
 * Функция проведения вычислительных экспериментов (бенчмарков) для 4-й главы курсовой работы.
 * Сравнивает время вставки и поиска четырёх структур данных:
 * 1. BlackWhiteArray (BWA) — исследуемая структура с каскадным слиянием.
 * 2. std::multiset — сбалансированное красно-чёрное дерево (поддерживает дубликаты).
 * 3. std::unordered_multiset — хэш-таблица на цепочках (поддерживает дубликаты).
 * 4. Отсортированный std::vector — классический массив с бинарным поиском.
 */
void run_benchmarks() {
    std::cout << "\n================ PERFORMANCE BENCHMARK ================\n";
    std::cout << "Comparing: BWA vs std::multiset vs std::unordered_multiset vs Sorted std::vector\n";
    std::cout << "Search queries per test: 10,000\n\n";

    // Размеры тестовых наборов данных (от 10 тысяч до 1 миллиона элементов)
    std::vector<size_t> test_sizes = {10000, 50000, 100000, 500000, 1000000};
    // Количество поисковых запросов для замера средней скорости поиска
    const size_t QUERIES_COUNT = 10000;

    // Инициализируем генератор случайных чисел с фиксированным seed (42)
    // для полной воспроизводимости результатов при повторных запусках
    std::mt19937 rng(42);
    std::uniform_int_distribution<int> dist(1, 100000000);

    // Печатаем шапку первой таблицы — время вставки (в миллисекундах)
    std::cout << "--- INSERTION TIME (milliseconds) ---\n";
    std::cout << std::left
              << std::setw(12) << "N"
              << std::setw(18) << "BWA (ms)"
              << std::setw(18) << "RB-Tree (ms)"
              << std::setw(18) << "HashTable (ms)"
              << std::setw(18) << "SortedVec (ms)" << "\n";
    std::cout << std::string(84, '-') << "\n";

    // Вспомогательная структура для накопления результатов поиска,
    // чтобы вывести их отдельной аккуратной таблицей после замеров вставки
    struct SearchResult {
        size_t n;
        double bwa_us;
        double mset_us;
        double hash_us;
        double vec_us;
    };
    std::vector<SearchResult> search_results;

    // Основной цикл по всем размерам тестовых выборок
    for (size_t n : test_sizes) {
        // 1. Генерируем массив случайных входных данных размера n
        std::vector<int> data(n);
        for (size_t i = 0; i < n; ++i) {
            data[i] = dist(rng);
        }

        // 2. Генерируем массив поисковых запросов:
        // чётные запросы гарантированно присутствуют в структуре (успешный поиск),
        // нечётные — случайные числа (имитация промахов при поиске)
        std::vector<int> queries(QUERIES_COUNT);
        for (size_t i = 0; i < QUERIES_COUNT; ++i) {
            queries[i] = (i % 2 == 0) ? data[i % n] : dist(rng);
        }

        // 3. Автоматически вычисляем минимальный ранг max_r,
        // достаточный для размещения n элементов (по формуле 3 * 2^R - 2 >= n)
        size_t max_r = 1;
        while ((3ULL * (1ULL << max_r) - 2) < n) {
            max_r++;
        }

        // ================= ЭТАП 1: ЗАМЕРЫ ВРЕМЕНИ ВСТАВКИ =================

        // 1.1. BlackWhiteArray (quiet = true отключает вывод в консоль)
        auto t1 = std::chrono::high_resolution_clock::now();
        BlackWhiteArray<int> bwa(max_r);
        for (int x : data) {
            bwa.insert(x, true);
        }
        auto t2 = std::chrono::high_resolution_clock::now();
        double bwa_ins_ms = std::chrono::duration<double, std::milli>(t2 - t1).count();

        // 1.2. std::multiset (красно-чёрное дерево с поддержкой дубликатов)
        t1 = std::chrono::high_resolution_clock::now();
        std::multiset<int> rb_tree;
        for (int x : data) {
            rb_tree.insert(x);
        }
        t2 = std::chrono::high_resolution_clock::now();
        double mset_ins_ms = std::chrono::duration<double, std::milli>(t2 - t1).count();

        // 1.3. std::unordered_multiset (хэш-таблица с поддержкой дубликатов)
        t1 = std::chrono::high_resolution_clock::now();
        std::unordered_multiset<int> hash_table;
        for (int x : data) {
            hash_table.insert(x);
        }
        t2 = std::chrono::high_resolution_clock::now();
        double hash_ins_ms = std::chrono::duration<double, std::milli>(t2 - t1).count();

        // 1.4. Отсортированный std::vector (пошаговая вставка с сохранением порядка).
        // При n > 100 000 квадратичная сложность O(N^2) занимает десятки секунд,
        // поэтому для больших n замер вставки пропускаем, а массив заполняем через std::sort
        // только для последующего тестирования скорости поиска.
        double vec_ins_ms = -1.0;
        std::vector<int> sorted_vec;
        if (n <= 100000) {
            t1 = std::chrono::high_resolution_clock::now();
            sorted_vec.reserve(n);
            for (int x : data) {
                auto pos = std::lower_bound(sorted_vec.begin(), sorted_vec.end(), x);
                sorted_vec.insert(pos, x);
            }
            t2 = std::chrono::high_resolution_clock::now();
            vec_ins_ms = std::chrono::duration<double, std::milli>(t2 - t1).count();
        } else {
            sorted_vec = data;
            std::sort(sorted_vec.begin(), sorted_vec.end());
        }

        // Выводим строку с результатами вставки для текущего размера n
        std::cout << std::left << std::fixed << std::setprecision(2)
                  << std::setw(12) << n
                  << std::setw(18) << bwa_ins_ms
                  << std::setw(18) << mset_ins_ms
                  << std::setw(18) << hash_ins_ms;

        if (vec_ins_ms >= 0) {
            std::cout << std::setw(18) << vec_ins_ms << "\n";
        } else {
            std::cout << std::setw(18) << "N/A (O(N^2))" << "\n";
        }

        // ================= ЭТАП 2: ЗАМЕРЫ ВРЕМЕНИ ПОИСКА =================
        // Ключевое слово volatile запрещает оптимизатору компилятора (при -O3)
        // вырезать циклы поиска, результат которых нигде далее не используется
        volatile size_t found_counter = 0;

        // 2.1. Поиск в BlackWhiteArray (O(log^2 N))
        t1 = std::chrono::high_resolution_clock::now();
        for (int q : queries) {
            if (bwa.search(q)) found_counter++;
        }
        t2 = std::chrono::high_resolution_clock::now();
        double bwa_srch_us = std::chrono::duration<double, std::micro>(t2 - t1).count();

        // 2.2. Поиск в std::multiset (O(log N))
        t1 = std::chrono::high_resolution_clock::now();
        for (int q : queries) {
            if (rb_tree.find(q) != rb_tree.end()) found_counter++;
        }
        t2 = std::chrono::high_resolution_clock::now();
        double mset_srch_us = std::chrono::duration<double, std::micro>(t2 - t1).count();

        // 2.3. Поиск в std::unordered_multiset (в среднем O(1))
        t1 = std::chrono::high_resolution_clock::now();
        for (int q : queries) {
            if (hash_table.find(q) != hash_table.end()) found_counter++;
        }
        t2 = std::chrono::high_resolution_clock::now();
        double hash_srch_us = std::chrono::duration<double, std::micro>(t2 - t1).count();

        // 2.4. Бинарный поиск в отсортированном std::vector (O(log N))
        t1 = std::chrono::high_resolution_clock::now();
        for (int q : queries) {
            if (std::binary_search(sorted_vec.begin(), sorted_vec.end(), q)) found_counter++;
        }
        t2 = std::chrono::high_resolution_clock::now();
        double vec_srch_us = std::chrono::duration<double, std::micro>(t2 - t1).count();

        // Сохраняем результаты поиска для вывода во вторую таблицу
        search_results.push_back({n, bwa_srch_us, mset_srch_us, hash_srch_us, vec_srch_us});
    }

    // Печатаем вторую таблицу — суммарное время 10 000 поисковых запросов (в микросекундах)
    std::cout << "\n--- SEARCH TIME for 10,000 queries (microseconds) ---\n";
    std::cout << std::left
              << std::setw(12) << "N"
              << std::setw(18) << "BWA (us)"
              << std::setw(18) << "RB-Tree (us)"
              << std::setw(18) << "HashTable (us)"
              << std::setw(18) << "SortedVec (us)" << "\n";
    std::cout << std::string(84, '-') << "\n";

    for (const auto& res : search_results) {
        std::cout << std::left << std::fixed << std::setprecision(2)
                  << std::setw(12) << res.n
                  << std::setw(18) << res.bwa_us
                  << std::setw(18) << res.mset_us
                  << std::setw(18) << res.hash_us
                  << std::setw(18) << res.vec_us << "\n";
    }
    std::cout << "=======================================================\n\n";
}

int main() {
    std::cout << "=== Welcome to Black-White Array Manager ===\n";
    std::cout << "Enter maximum rank for the structure (e.g., 3, 4, 5): ";
    size_t user_max_rank;

    // Считываем максимальный ранг структуры с защитой от некорректного ввода
    if (!(std::cin >> user_max_rank)) {
        std::cout << "Invalid input. Using default max_rank = 4.\n";
        user_max_rank = 4;
        std::cin.clear();
        std::cin.ignore(10000, '\n');
    }

    // Создаём экземпляр шаблонного класса BlackWhiteArray для целых чисел
    BlackWhiteArray<int> bwa(user_max_rank);
    std::cout << "Structure initialized. Total allocated cells: " << bwa.get_total_capacity() << "\n\n";
    
    int choice = 0;
    // Главный цикл интерактивного консольного меню
    while (true) {
        std::cout << "--- MENU ---\n";
        std::cout << "1. Insert element\n";
        std::cout << "2. Search element\n";
        std::cout << "3. Print current structure\n";
        std::cout << "4. Run benchmarks (for coursework)\n";
        std::cout << "5. Exit\n";
        std::cout << "Enter your choice: ";

        if (!(std::cin >> choice)) {
            std::cout << "Please enter a valid number.\n\n";
            std::cin.clear();
            std::cin.ignore(10000, '\n');
            continue;
        }
        
        if (choice == 1) {
            // Ручная вставка одного элемента (quiet = false, печатает пошаговый лог)
            int val;
            std::cout << "Enter integer to insert: ";
            if (std::cin >> val) {
                try {
                    bwa.insert(val);
                } catch (const std::exception& e) {
                    std::cerr << e.what() << "\n";
                }
            } else {
                std::cout << "Invalid integer.\n";
                std::cin.clear();
                std::cin.ignore(10000, '\n');
            }
        }
        else if (choice == 2) {
            // Поиск элемента по всем активным сегментам структуры
            int target;
            std::cout << "Enter integer to search: ";
            if (std::cin >> target) {
                if (bwa.search(target)) {
                    std::cout << " >> FOUND: Element " << target << " exists in BWA!\n";
                } else {
                    std::cout << " >> NOT FOUND: Element " << target << " is not in BWA.\n";
                }
            } else {
                std::cout << "Invalid integer.\n";
                std::cin.clear();
                std::cin.ignore(10000, '\n');
            }
        }
        else if (choice == 3) {
            // Визуализация состояния белых и чёрных сегментов по рангам
            bwa.print_structure();
        }
        else if (choice == 4) {
            // Запуск серии замеров производительности для отчёта
            run_benchmarks();
        }
        else if (choice == 5) {
            std::cout << "Exiting. Goodbye!\n";
            break;
        }
        else {
            std::cout << "Unknown choice. Try again.\n";
        }
        std::cout << "\n";
    }
    return 0;
}
