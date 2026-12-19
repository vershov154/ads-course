#include <iostream>
#include <vector>
#include <algorithm>
#include <stdexcept>

template <typename T>
class BlackWhiteArray {
private:
    size_t max_rank;       // текущий максимально допустимый ранг сегментов в структуре
    size_t total_capacity; // суммарное выделенное количество ячеек типа T
    size_t current_size;   // текущее количество элементов в структуре
    size_t realloc_count;  // счётчик перевыделений пула памяти

    std::vector<T> memory_pool; // единый пул памяти. Все сегменты лежат друг за другом.
    size_t white_zone_offset;
    size_t black_zone_offset;

    std::vector<bool> white_filled;
    std::vector<bool> black_filled;

    /**
     * Вспомогательная функция расчета физического индекса первой ячейки нужного сегмента
     * внутри единого вектора memory_pool.
     */
    size_t get_segment_index(bool is_black, size_t rank) const {
        // Сумма размеров предыдущих сегментов в этой зоне: 2^0 + 2^1 + ... + 2^(rank-1) = 2^rank - 1
        size_t internal_offset = (1ULL << rank) - 1;
        if (is_black) {
            return black_zone_offset + internal_offset;
        } else {
            return white_zone_offset + internal_offset;
        }
    }

    /**
     * Динамическое расширение структуры на один новый уровень (max_rank + 1)
     * при заполнении текущего максимального ранга.
     */
    void expand() {
        size_t new_max_rank = max_rank + 1;
        if (new_max_rank >= 62) {
            throw std::overflow_error("Maximum bit-shift rank exceeded.");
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
    /**
     * Конструктор структуры.
     * Выделяет всю необходимую память единым блоком.
     */
    BlackWhiteArray(size_t max_r = 2)
        : max_rank(max_r), current_size(0), realloc_count(1) {
        // Белая зона имеет ранги от 0 до max_rank включительно -> суммарно 2^(max_rank + 1) - 1
        size_t white_size = (1ULL << (max_rank + 1)) - 1; 
        // Чёрная зона имеет ранги от 0 до max_rank - 1 -> суммарно 2^max_rank - 1
        size_t black_size = (1ULL << max_rank) - 1;
        
        total_capacity = white_size + black_size;
        
        // Выделяем память (требуется конструктор по умолчанию для T)
        memory_pool.resize(total_capacity);

        white_zone_offset = 0;
        black_zone_offset = white_size;

        white_filled.resize(max_rank + 1, false);
        black_filled.resize(max_rank, false);
    }

    /**
     * Вставка нового элемента с каскадным слиянием при переполнении.
     */
    void insert(const T& value) {
        std::cout << "[Insert] Attempting to add value: " << value << "\n";
        
        // Временный буфер, который мы несем снизу вверх при слияниях
        std::vector<T> carry = { value };
        size_t current_rank = 0;

        while (true) {
            size_t seg_size = (1ULL << current_rank); 

            // СЛУЧАЙ 1: Белый сегмент текущего ранга свободен
            if (!white_filled[current_rank]) {
                size_t dest_idx = get_segment_index(false, current_rank);
                std::copy(carry.begin(), carry.end(), memory_pool.begin() + dest_idx);
                white_filled[current_rank] = true; 
                current_size++;
                std::cout << " -> Successfully written to White segment of rank " << current_rank << "\n";
                break;
            }
            // СЛУЧАЙ 2: Белый занят, но Чёрный сегмент свободен (для рангов < max_rank)
            else if (current_rank < max_rank && !black_filled[current_rank]) {
                size_t dest_idx = get_segment_index(true, current_rank);
                std::copy(carry.begin(), carry.end(), memory_pool.begin() + dest_idx);
                black_filled[current_rank] = true; 
                current_size++;
                std::cout << " -> Successfully written to Black segment of rank " << current_rank << "\n";
                break;
            }
                        // СЛУЧАЙ 3: Переполнение!
            else {
                // Если дошли до максимального ранга — расширяем структуру, 
                // чтобы появился чёрный сегмент для current_rank, и кладем данные туда
                if (current_rank == max_rank) {
                    expand();
                    std::cout << " ** Capacity limit reached! Expanded structure to max_rank = "
                              << max_rank << " (new capacity: " << total_capacity << ")\n";

                    size_t dest_idx = get_segment_index(true, current_rank);
                    std::copy(carry.begin(), carry.end(), memory_pool.begin() + dest_idx);
                    black_filled[current_rank] = true;
                    current_size++;
                    std::cout << " -> Successfully written to Black segment of rank " << current_rank << "\n";
                    break;
                }

                std::cout << " !! Out of space at rank " << current_rank << ". Launching cascading merge...\n";
                
                size_t w_idx = get_segment_index(false, current_rank);
                size_t b_idx = get_segment_index(true, current_rank);
                
                // Создаем новый буфер удвоенного размера для перехода на следующий ранг
                std::vector<T> next_carry(seg_size * 2);
                
                // Сливаем два отсортированных сегмента (Белый и Чёрный) в next_carry
                std::merge(memory_pool.begin() + w_idx, memory_pool.begin() + w_idx + seg_size,
                           memory_pool.begin() + b_idx, memory_pool.begin() + b_idx + seg_size,
                           next_carry.begin());

                // Очищаем оба старых сегмента
                white_filled[current_rank] = false;
                black_filled[current_rank] = false;
                
                // Старый carry кладем в освободившийся Белый сегмент текущего ранга
                size_t dest_idx = get_segment_index(false, current_rank);
                std::copy(carry.begin(), carry.end(), memory_pool.begin() + dest_idx);
                white_filled[current_rank] = true;
                
                std::cout << " -> Kept previous carry at White segment of rank " << current_rank << "\n";
                
                // Поднимаемся на ранг выше с новым удвоенным массивом
                carry = std::move(next_carry);  
                current_rank++;
            }
        }
    }

    /**
     * Поиск элемента в структуре (бинарный поиск по каждому заполненному сегменту).
     */
    bool search(const T& target) const {
        for (size_t r = 0; r <= max_rank; ++r) {
            size_t seg_size = (1ULL << r);

            // Проверяем Белый сегмент ранга r
            if (white_filled[r]) {
                size_t idx = get_segment_index(false, r);
                if (std::binary_search(memory_pool.begin() + idx, memory_pool.begin() + idx + seg_size, target)) {
                    return true;
                }
            }
        
            // Проверяем Чёрный сегмент ранга r
            if (r < max_rank && black_filled[r]) {
                size_t idx = get_segment_index(true, r);
                if (std::binary_search(memory_pool.begin() + idx, memory_pool.begin() + idx + seg_size, target)) {
                    return true;
                }
            }
        }
        return false;
    }

    /**
     * Визуализация текущего состояния всех рангов и зон в консоли.
     */
    void print_structure() const {
        std::cout << "\n================ CURRENT BWA STATE ================\n";
        std::cout << "Elements: " << current_size << " / " << total_capacity
                  << " | Max Rank: " << max_rank
                  << " | Reallocations: " << realloc_count << "\n";
        std::cout << "---------------------------------------------------\n";

        for (size_t r = 0; r <= max_rank; ++r) {
            size_t seg_size = (1ULL << r);
            std::cout << "Rank " << r << " (Size " << seg_size << ") | ";
            
            std::cout << "White: ";
            if (white_filled[r]) {
                size_t idx = get_segment_index(false, r);
                std::cout << "[ ";
                for (size_t i = 0; i < seg_size; ++i) {
                    std::cout << memory_pool[idx + i] << " ";
                }
                std::cout << "] ";
            } else {
                std::cout << "[ Empty ] ";
            }

            std::cout << "| Black: ";
            if (r < max_rank) {
                if (black_filled[r]) {
                    size_t idx = get_segment_index(true, r);
                    std::cout << "[ ";
                    for (size_t i = 0; i < seg_size; ++i) {
                        std::cout << memory_pool[idx + i] << " ";
                    }
                    std::cout << "]";
                } else {
                    std::cout << "[ Empty ]";
                }
            } else {
                std::cout << "[ None ]";
            }
            std::cout << "\n";
        }
        std::cout << "===================================================\n\n";
    }

    size_t get_total_capacity() const { return total_capacity; }
    size_t get_max_rank() const { return max_rank; }
    size_t get_realloc_count() const { return realloc_count; }
    size_t size() const { return current_size; }
};

int main() {
    std::cout << "=== Welcome to Dynamic Black-White Array Manager ===\n";

    // Жестко задаем начальный максимальный ранг = 2
    BlackWhiteArray<int> bwa(2);
    std::cout << "Structure initialized (max_rank = " << bwa.get_max_rank()
              << "). Initial allocated cells: " << bwa.get_total_capacity() << "\n\n";

    int choice = 0;
    while (true) {
        std::cout << "--- MENU ---\n";
        std::cout << "1. Insert element\n";
        std::cout << "2. Search element\n";
        std::cout << "3. Print current structure\n";
        std::cout << "4. Exit\n";
        std::cout << "Enter your choice: ";

        if (!(std::cin >> choice)) {
            std::cout << "Please enter a valid number.\n\n";
            std::cin.clear();
            std::cin.ignore(10000, '\n');
            continue;
        }

        if (choice == 1) {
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
        } else if (choice == 2) {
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
        } else if (choice == 3) {
            bwa.print_structure();
        } else if (choice == 4) {
            std::cout << "Exiting. Goodbye!\n";
            break;
        } else {
            std::cout << "Unknown choice. Try again.\n";
        }
        std::cout << "\n";
    }

    return 0;
}
