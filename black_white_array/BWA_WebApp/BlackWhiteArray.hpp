#pragma once

#include <vector>
#include <algorithm>
#include <stdexcept>
#include <string>
#include <sstream>

// Структура для фиксации одного шага алгоритма (для пошаговой анимации в браузере)
struct AlgoStep {
    std::string action;     // "start", "check", "target_white", "write_white", "target_black", "write_black", "merge", "merge_done", "expand", "found", "not_found"
    std::string zone;       // "white", "black", "both", "none"
    size_t rank;
    std::string message;
    std::string carry_json; // текущее содержимое буфера carry в виде JSON-массива
    std::string state_json; // промежуточный снимок всей структуры на данном шаге
    int cell_idx = -1;      // индекс проверяемой ячейки внутри сегмента (-1 если выделяется весь сегмент)
};

template <typename T>
class BlackWhiteArray {
private:
    size_t max_rank;       // текущий максимальный ранг сегментов
    size_t total_capacity; // суммарное количество ячеек в пуле
    size_t current_size;   // текущее количество элементов в структуре

    std::vector<T> memory_pool; // единый непрерывный пул памяти
    size_t white_zone_offset;
    size_t black_zone_offset;

    std::vector<bool> white_filled;
    size_t realloc_count;  // счётчик перевыделений памяти (для статистики O(log N))
    std::vector<bool> black_filled;

    size_t get_segment_index(bool is_black, size_t rank) const {
        size_t internal_offset = (1ULL << rank) - 1;
        return is_black ? (black_zone_offset + internal_offset)
                        : (white_zone_offset + internal_offset);
    }

    std::string vec_to_json(const std::vector<T>& vec) const {
        std::ostringstream oss;
        oss << "[";
        for (size_t i = 0; i < vec.size(); ++i) {
            if (i > 0) oss << ",";
            oss << vec[i];
        }
        oss << "]";
        return oss.str();
    }

    /**
     * Динамическое расширение структуры на один новый уровень (max_rank + 1),
     * что увеличивает общую ёмкость пула памяти примерно в 2 раза.
     */
    void expand() {
        size_t new_max_rank = max_rank + 1;
        if (new_max_rank >= 62) {
            throw std::overflow_error("Достигнут аппаратный предел разрядности индексации.");
        }

        size_t new_white_size = (1ULL << (new_max_rank + 1)) - 1;
        size_t new_black_size = (1ULL << new_max_rank) - 1;
        size_t new_total_capacity = new_white_size + new_black_size;

        std::vector<T> new_pool(new_total_capacity);
        size_t new_white_offset = 0;
        size_t new_black_offset = new_white_size;

        // Переносим заполненные Белые сегменты в новый пул
        for (size_t r = 0; r <= max_rank; ++r) {
            if (white_filled[r]) {
                size_t seg_size = (1ULL << r);
                size_t old_idx = get_segment_index(false, r);
                size_t new_idx = new_white_offset + ((1ULL << r) - 1);
                std::move(memory_pool.begin() + old_idx,
                          memory_pool.begin() + old_idx + seg_size,
                          new_pool.begin() + new_idx);
            }
        }

        // Переносим заполненные Чёрные сегменты в новый пул
        for (size_t r = 0; r < max_rank; ++r) {
            if (black_filled[r]) {
                size_t seg_size = (1ULL << r);
                size_t old_idx = get_segment_index(true, r);
                size_t new_idx = new_black_offset + ((1ULL << r) - 1);
                std::move(memory_pool.begin() + old_idx,
                          memory_pool.begin() + old_idx + seg_size,
                          new_pool.begin() + new_idx);
            }
        }

        // Обновляем параметры структуры
        max_rank = new_max_rank;
        total_capacity = new_total_capacity;
        memory_pool = std::move(new_pool);
        white_zone_offset = new_white_offset;
        black_zone_offset = new_black_offset;

        white_filled.resize(max_rank + 1, false);
        black_filled.resize(max_rank, false);
        realloc_count++;
    }

public:
    BlackWhiteArray(size_t initial_max_r = 3)
        : max_rank(initial_max_r), current_size(0), realloc_count(1) {
        size_t white_size = (1ULL << (max_rank + 1)) - 1;
        size_t black_size = (1ULL << max_rank) - 1;
        total_capacity = white_size + black_size;

        memory_pool.resize(total_capacity);
        white_zone_offset = 0;
        black_zone_offset = white_size;

        white_filled.resize(max_rank + 1, false);
        black_filled.resize(max_rank, false);
    }

    /**
     * Динамическая вставка элемента с автоматическим расширением при достижении max_rank.
     */
    void insert(const T& value, std::vector<AlgoStep>* steps = nullptr) {
        std::vector<T> carry = { value };
        size_t current_rank = 0;

        if (steps) {
            steps->push_back({"start", "none", 0,
                "Начинаем вставку: помещаем элемент в буфер переноса (Carry) и проверяем Ранг 0.",
                vec_to_json(carry), to_json()});
        }

        while (true) {
            size_t seg_size = (1ULL << current_rank);

            // СЛУЧАЙ 1: Белый сегмент свободен
            if (!white_filled[current_rank]) {
                if (steps) {
                    steps->push_back({"target_white", "white", current_rank,
                        "Белый сегмент ранга " + std::to_string(current_rank) + " свободен — готовимся переместить Carry туда.",
                        vec_to_json(carry), to_json()});
                }

                size_t dest_idx = get_segment_index(false, current_rank);
                std::copy(carry.begin(), carry.end(), memory_pool.begin() + dest_idx);
                white_filled[current_rank] = true;
                current_size++;

                if (steps) {
                    steps->push_back({"write_white", "white", current_rank,
                        "Данные из Carry записаны в Белый сегмент ранга " + std::to_string(current_rank) + ". Вставка завершена!",
                        "[]", to_json()});
                }
                break;
            }
            // СЛУЧАЙ 2: Белый занят, Чёрный свободен
            else if (current_rank < max_rank && !black_filled[current_rank]) {
                if (steps) {
                    steps->push_back({"target_black", "black", current_rank,
                        "Белый сегмент занят, но Чёрный ранга " + std::to_string(current_rank) + " свободен — готовимся переместить Carry туда.",
                        vec_to_json(carry), to_json()});
                }

                size_t dest_idx = get_segment_index(true, current_rank);
                std::copy(carry.begin(), carry.end(), memory_pool.begin() + dest_idx);
                black_filled[current_rank] = true;
                current_size++;

                if (steps) {
                    steps->push_back({"write_black", "black", current_rank,
                        "Данные из Carry записаны в Чёрный сегмент ранга " + std::to_string(current_rank) + ". Вставка завершена!",
                        "[]", to_json()});
                }
                break;
            }
            // СЛУЧАЙ 3: Оба сегмента ранга заняты -> каскадное слияние (или расширение на потолке)
            else {
                if (current_rank == max_rank) {
                    expand(); // Выделяем новый уровень max_rank + 1
                    if (steps) {
                        steps->push_back({"expand", "none", max_rank,
                            "Достигнут предел текущего ранга! Выделен новый уровень: Ранг " + std::to_string(max_rank) +
                            " (ёмкость удвоена до " + std::to_string(total_capacity) + ").",
                            vec_to_json(carry), to_json()});
                    }

                    // Сразу записываем carry в только что открывшийся Чёрный сегмент
                    if (steps) {
                        steps->push_back({"target_black", "black", current_rank,
                            "После расширения Чёрный сегмент ранга " + std::to_string(current_rank) + " стал доступен — перемещаем Carry туда.",
                            vec_to_json(carry), to_json()});
                    }

                    size_t dest_idx = get_segment_index(true, current_rank);
                    std::copy(carry.begin(), carry.end(), memory_pool.begin() + dest_idx);
                    black_filled[current_rank] = true;
                    current_size++;

                    if (steps) {
                        steps->push_back({"write_black", "black", current_rank,
                            "Данные из Carry записаны в Чёрный сегмент ранга " + std::to_string(current_rank) + ". Вставка завершена!",
                            "[]", to_json()});
                    }
                    break;
                }

                if (steps) {
                    steps->push_back({"merge", "both", current_rank,
                        "Ранг " + std::to_string(current_rank) + " переполнен! Сливаем Белый и Чёрный сегменты (std::merge)...",
                        vec_to_json(carry), to_json()});
                }

                size_t w_idx = get_segment_index(false, current_rank);
                size_t b_idx = get_segment_index(true, current_rank);

                std::vector<T> next_carry(seg_size * 2);
                std::merge(memory_pool.begin() + w_idx, memory_pool.begin() + w_idx + seg_size,
                           memory_pool.begin() + b_idx, memory_pool.begin() + b_idx + seg_size,
                           next_carry.begin());

                white_filled[current_rank] = false;
                black_filled[current_rank] = false;

                size_t dest_idx = get_segment_index(false, current_rank);
                std::copy(carry.begin(), carry.end(), memory_pool.begin() + dest_idx);
                white_filled[current_rank] = true;

                carry = std::move(next_carry);
                current_rank++;

                if (steps) {
                    steps->push_back({"merge_done", "white", current_rank - 1,
                        "Старый буфер записан в Белый сегмент ранга " + std::to_string(current_rank - 1) +
                        ", а объединённый массив переходит в Carry для проверки ранга " + std::to_string(current_rank) + ".",
                        vec_to_json(carry), to_json()});
                }
            }
        }
    }

    bool search(const T& target, std::vector<AlgoStep>* steps = nullptr) const {
        // Если визуализация не нужна (тесты, бенчмарки) — используем быстрый стандартный поиск
        if (!steps) {
            for (size_t r = 0; r <= max_rank; ++r) {
                size_t seg_size = (1ULL << r);
                if (white_filled[r]) {
                    size_t idx = get_segment_index(false, r);
                    if (std::binary_search(memory_pool.begin() + idx, memory_pool.begin() + idx + seg_size, target)) return true;
                }
                if (r < max_rank && black_filled[r]) {
                    size_t idx = get_segment_index(true, r);
                    if (std::binary_search(memory_pool.begin() + idx, memory_pool.begin() + idx + seg_size, target)) return true;
                }
            }
            return false;
        }

        // Пошаговый бинарный поиск по ячейкам для визуализации
        std::string current_snap = to_json();
        auto search_segment = [&](bool is_black, size_t r) -> bool {
            std::string zone_name = is_black ? "black" : "white";
            std::string zone_ru = is_black ? "Чёрном" : "Белом";
            size_t base_idx = get_segment_index(is_black, r);
            int left = 0;
            int right = static_cast<int>(1ULL << r) - 1;

            while (left <= right) {
                int mid = left + (right - left) / 2;
                const T& val = memory_pool[base_idx + mid];

                if (val == target) {
                    steps->push_back({"found", zone_name, r,
                        "Найдено! Элемент в ячейке [" + std::to_string(mid) + "] (" + zone_ru + " сегмент ранга " + std::to_string(r) + ") совпал с искомым.",
                        "[]", current_snap, mid});
                    return true;
                } else if (val < target) {
                    steps->push_back({"check", zone_name, r,
                        "Проверяем ячейку [" + std::to_string(mid) + "] в " + zone_ru + " сегменте ранга " + std::to_string(r) + ": значение меньше искомого, сдвигаем левую границу вправо.",
                        "[]", current_snap, mid});
                    left = mid + 1;
                } else {
                    steps->push_back({"check", zone_name, r,
                        "Проверяем ячейку [" + std::to_string(mid) + "] в " + zone_ru + " сегменте ранга " + std::to_string(r) + ": значение больше искомого, сдвигаем правую границу влево.",
                        "[]", current_snap, mid});
                    right = mid - 1;
                }
            }
            return false;
        };

        for (size_t r = 0; r <= max_rank; ++r) {
            if (white_filled[r] && search_segment(false, r)) return true;
            if (r < max_rank && black_filled[r] && search_segment(true, r)) return true;
        }

        steps->push_back({"not_found", "none", 0, "Поиск завершён: элемент отсутствует во всех заполненных сегментах.", "[]", current_snap, -1});
        return false;
    }


    std::string to_json() const {
        std::ostringstream oss;
        oss << "{\"max_rank\":" << max_rank
            << ",\"capacity\":" << total_capacity
            << ",\"size\":" << current_size
            << ",\"reallocs\":" << realloc_count
            << ",\"ranks\":[";
        for (size_t r = 0; r <= max_rank; ++r) {
            if (r > 0) oss << ",";
            size_t seg_size = (1ULL << r);
            oss << "{\"rank\":" << r << ",\"size\":" << seg_size << ",";

            oss << "\"white_filled\":" << (white_filled[r] ? "true" : "false") << ",\"white\":[";
            if (white_filled[r]) {
                size_t idx = get_segment_index(false, r);
                for (size_t i = 0; i < seg_size; ++i) {
                    if (i > 0) oss << ",";
                    oss << memory_pool[idx + i];
                }
            }
            oss << "],";

            bool has_black = (r < max_rank);
            oss << "\"has_black\":" << (has_black ? "true" : "false") << ",";
            oss << "\"black_filled\":" << (has_black && black_filled[r] ? "true" : "false") << ",\"black\":[";
            if (has_black && black_filled[r]) {
                size_t idx = get_segment_index(true, r);
                for (size_t i = 0; i < seg_size; ++i) {
                    if (i > 0) oss << ",";
                    oss << memory_pool[idx + i];
                }
            }
            oss << "]}";
        }
        oss << "]}";
        return oss.str();
    }

    size_t get_total_capacity() const { return total_capacity; }
    size_t get_max_rank() const { return max_rank; }
    size_t get_realloc_count() const { return realloc_count; }
    size_t size() const { return current_size; }
};
