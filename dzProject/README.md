# Компилятор Funny для JVM

## Что реализовано

- Компилятор языка Funny с генерацией байт-кода JVM.
- Лексический и синтаксический анализ исходных программ.
- Построение AST и семантический анализ: проверка имён и типов.
- Генерация промежуточного представления (IR).
- Генерация Jasmin-кода и последующая сборка `.class` с помощью `jasmin.jar`.
- Поддержка арифметических выражений, присваиваний, вызовов функций, `if/else` и `while`.
- Поддержка массивов на основе предоставленного класса `ImmutableIntArray`.
- Функциональное обновление массивов: операция записи создаёт новый массив, который сохраняется в переменную.
- Поддержка функций с несколькими возвращаемыми значениями через `int[]`.
- Обработка ошибок компиляции и исключений JVM.
- CLI для компиляции и запуска программ Funny.
- Набор автоматических тестов на корректные программы и ошибочные сценарии.

## Используемые технологии

- C++20 — реализация компилятора.
- CMake — конфигурация и сборка проекта.
- Jasmin — генерация JVM `.class` из Jasmin-кода.
- Java — запуск скомпилированных программ.
- GoogleTest — автоматические тесты.
- `ImmutableIntArray` — рантайм-класс для реализации массивов Funny.

## Сборка проекта

### 1. Клонирование репозитория

```bash
git clone https://github.com/ArtemSharlay/TVDSL.git
cd TVDSL/dzProject
```

Если проект уже находится на компьютере, откройте терминал в папке `dzProject`.

### 2. Конфигурация CMake

```bash
cmake -S . -B build
```

CMake создаст папку `build` и подготовит файлы для сборки проекта.

### 3. Компиляция

**Windows (генератор Visual Studio):**

```bash
cmake --build build --config Debug
```

**Linux / macOS или генераторы с одной конфигурацией:**

```bash
cmake --build build
```

После успешной сборки исполняемый файл будет находиться в `build/Debug/dzProject.exe` для Windows с Visual Studio.

## Запуск программы

Для компиляции и запуска функции Funny используется команда:

**Windows:**

```powershell
.\build\Debug\dzProject.exe run programm.funny factorial 5 --jasmin jasmin.jar
```

**Linux / macOS:**

```bash
./build/dzProject run programm.funny factorial 5 --jasmin jasmin.jar
```

Общий формат команды:

```text
dzProject.exe run <source.funny> <functionName> [args...] --jasmin jasmin.jar
```

Где:

- `<source.funny>` — исходный файл программы;
- `<functionName>` — функция Funny, которую требуется запустить;
- `[args...]` — аргументы функции;
- `--jasmin` — путь к `jasmin.jar`.

Компилятор генерирует Jasmin-код, собирает его в `.class` и запускает программу на JVM. Для работы с массивами используется `funny-runtime.jar`.

## Запуск тестов

В проекте предусмотрен набор автоматических тестов `FunnyTests`.

**Windows (Visual Studio):**

```bash
ctest --test-dir build -C Debug --output-on-failure
```

**Linux / macOS или генераторы с одной конфигурацией:**

```bash
ctest --test-dir build --output-on-failure
```

## Реализация массивов

Массивы Funny представлены типом `ImmutableIntArray` из `funny-runtime.jar`.

## Множественный возврат

Функции могут возвращать несколько значений. Для представления результата используется JVM-массив `int[]`. Порядок значений соответствует порядку переменных в объявлении `returns`.

## Исключения

Для ошибок времени выполнения используются стандартные исключения JVM. В частности, деление на ноль приводит к `ArithmeticException`, а некорректное обращение к элементу массива — к `ArrayIndexOutOfBoundsException`.

## Структура проекта

- `src/` — исходный код компонентов компилятора;
- `include/` — заголовочные файлы;
- `tests/` — автоматические тесты;
- `jasmin.jar` — инструмент генерации JVM-классов;
- `funny-runtime.jar` — рантайм-класс `ImmutableIntArray`;
- `programm.funny` — пример исходной программы.
## Бонусные возможности

### Runtime-проверки `assert` и `assume`

По умолчанию `assert` и `assume` остаются аннотациями и не добавляют проверок в JVM-код. Для включения runtime-проверок передайте флаг `--runtime-asserts`:

```cmd
build\Debug\dzProject.exe run programm.funny check_sorted "[1,2,3]" --runtime-asserts --jasmin jasmin.jar
```

При включённом флаге компилятор генерирует проверку поддерживаемого предиката. Если он ложен, JVM выбрасывает `IllegalStateException`. Если флаг выключен, runtime-код для этих аннотаций не генерируется. Сейчас генератор runtime-проверок поддерживает логические связки, отрицание, импликацию и сравнения; кванторы и вызовы формул в JVM-подмножестве пока не поддерживаются.

### Частичная translation validation для peephole-правил

Скрипт `tools/translation_validation.py` формирует SMT-LIB и вызывает Z3 для проверки эквивалентности двух алгебраических преобразований, которые присутствуют в IR-оптимизаторе: `x + 0 -> x` и `x * 1 -> x`. Эквивалентность проверяется поиском контрпримера: `unsat` означает, что контрпример не найден; `sat` для намеренно испорченного правила демонстрирует контрпример.

```cmd
python tools/translation_validation.py --rule add-zero
python tools/translation_validation.py --rule mul-one
python tools/translation_validation.py --rule add-zero --mutant
python tools/translation_validation.py --rule mul-one --mutant
```

Нужен установленный Z3 CLI (`z3` должен находиться в `PATH`, либо укажите `--z3`). Это демонстрационная проверка выбранных правил, а не автоматическая проверка произвольных IR-блоков.
