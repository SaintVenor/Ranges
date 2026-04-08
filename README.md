# Проект: Ranges (Библиотека ленивых адаптеров диапазонов)

**Ranges** — это библиотека адаптеров диапазонов, позволяющая строить выразительные и эффективные пайплайны обработки данных в стиле `Dir | Filter | Transform | ...`. Библиотека реализует ленивые вычисления, использует минимальный объём памяти. Все операции, кроме `AggregateByKey` и `Join`, работают с константной памятью и поддерживают `input_iterator`.

---

> К сожалению, по правилам моего учебного заведения, я не могу публиковать свои работы до окончания семестра, поэтому lib сейчас пустует. Но я готов показать в онлайне проект и ответить на все вопросы по нему. 

---

## Что реализовано в проекте

### Основные адаптеры
*   **Dir** — рекурсивный или обычный обход директории
*   **OpenFiles** — открытие файловых потоков
*   **Split** — разбиение потока по произвольным разделителям
*   **Transform** — преобразование каждого элемента через функцию
*   **Filter** — фильтрация по предикату
*   **DropNullopt** — удаление `std::nullopt` из потока `std::optional`
*   **Out / Write** — вывод в поток с разделителем
*   **AsVector** — упаковка результата в `std::vector`
*   **AsDataFlow** — обёртка любого контейнера в диапазон
*   **Join** — LEFT JOIN двух потоков по ключу (аналог SQL)
*   **AggregateByKey** — группировка и агрегация по ключу
*   **SplitExpected** — разделение `std::expected` на два независимых потока (успех/ошибка)

### Технические особенности
*   Собственные итераторы
*   Полная совместимость с range-based for
*   Минимальное потребление памяти (O(1) для ленивых адаптеров)
*   Корректная работа с большими директориями и файлами

---

## Примеры использования

### Частотность слов во всех .txt файлах
```cpp
Dir(argv[1], true) 
    | Filter([](const std::filesystem::path& p){ 
        return p.extension() == ".txt"; 
      })
    | OpenFiles()
    | Split("\n ,.;:!?")
    | Transform([](std::string token) { 
        std::transform(token.begin(), token.end(), token.begin(), ::tolower); 
        return token; 
      })
    | AggregateByKey(0uz, 
        [](const std::string&, size_t& count){ ++count; },
        [](const std::string& token){ return token; })
    | Transform([](const auto& p){ 
        return std::format("{} - {}", p.first, p.second); 
      })
    | Out(std::cout);
```

### Пример с Join и SplitExpected
```cpp
auto [errors, successes] = some_expected_range 
    | SplitExpected();

successes | Transform(...) | AsVector();
errors    | Out(std::cerr);
```

### Простой фильтр и трансформация
```cpp
std::vector<int> data = {1, 2, 3, 4, 5, 6};
AsDataFlow(data) 
    | Filter([](int x){ return x % 2 == 0; })
    | Transform([](int x){ return x * x; })
    | AsVector();
```

---
