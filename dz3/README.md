# HW3: типы и семантические проверки

## Структура проекта

```text
dz3/
├── CMakeLists.txt
├── dz3.cpp
├── include/
│   ├── ast/
│   ├── parser/
│   ├── json/
│   ├── semantic_analyzer/
│   └── dfa/
├── resources/
│   └── lexer.dfa
├── src/
│   ├── parser/
│   ├── semantic_analyzer/
│   └── dfa/
│  
└── test/
    └── semanticTest.cpp
```

```
Основные задачи:

проверка корректности объявлений переменных, функций и формул;

построение и проверка таблиц символов;

проверка областей видимости;

определение и проверка типов выражений;

вывод типов локальных переменных;

проверка вызовов функций и формул;

проверка типов операторов и предикатов;

обнаружение семантических ошибок с указанием позиции в исходном коде;
если переменная не объявлена в uses, её тип выводится по первому присваиванию и добавляется в locals.
```

## Сборка проекта

### 1. Клонирование репозитория

```bash
git clone https://github.com/ArtemSharlay/TVDSL.git
cd TVDSL
```

Если проект уже находится на компьютере, откройте терминал в корневой папке проекта.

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

После успешной сборки будут созданы исполняемые файлы `dz3` и `semantic_tests`.

## Запуск программы

**Windows (Visual Studio):**

```powershell
.\build\Debug\dz3.exe
```

**Linux / macOS:**

```bash
./build/dz3
```

## Запуск тестов

В проекте предусмотрен набор тестов `parser_tests`, проверяющий работу парсера.

**Windows (Visual Studio):**

```bash
ctest --test-dir build -C Debug --output-on-failure
```

**Linux / macOS или генераторы с одной конфигурацией:**

```bash
ctest --test-dir build --output-on-failure
```
