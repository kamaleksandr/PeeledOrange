markdown
# 🍊 PeeledOrange

**PeeledOrange** — высокопроизводительный асинхронный движок для создания EAV-систем (Entity-Attribute-Value) на C++14 и Java.

Разработан для highload-проектов, где критичны скорость обработки запросов, эффективная работа с сокетами и асинхронный доступ к базам данных.

## 📦 Состав

- **`engine/`** — C++14 библиотека: асинхронный epoll-сервер, TCP-соединения, буферизация, таймауты, опциональный TLS, абстрактный DB-клиент, асинхронный файловый клиент.
- **`client/`** — Java-клиент: бинарный протокол, сериализация EAV-модели (EavTask, Attribute, EntityL).
- **`examples/`** — готовые примеры использования (echo-сервер, демо с асинхронными callback БД, демо с асинхронной работой с файлами).


## 🚀 Возможности

- **Асинхронный I/O** на epoll (один поток, неблокирующие сокеты).
- **Собственный бинарный протокол** с CRC16, переменной длиной полей, поддержкой фрагментации.
- **Поддержка TLS/SSL** (опционально, через `-DENABLE_TLS=ON`).
- **Абстрактный DB-клиент** — легко подключить PostgreSQL или любую другую БД (пример в `demo_db.cpp`).
- **Асинхронная работа с файлами** (опционально, через `-DENABLE_FILE_ASYNC=ON`) — дисковые операции (`pread`/`pwrite`) выполняются в пуле потоков, не блокируя `epoll`. Интеграция через `eventfd`.
- **Проверка целостности данных**: CRC для заголовков и EAV-данных (до 64 КБ).

## 📊 Результаты нагрузочного тестирования

Тесты проводились на сервере: 4 vCPU, 4.5 ГБ RAM, AlmaLinux 8.  
PostgreSQL с настройками по умолчанию (синхронный коммит). Клиент — Windows 10, 30 потоков, корпоративная сеть.

| Тип нагрузки | RPS (стабильно) | Латентность |
|--------------|-----------------|--------|--------------|
| **PING** (пустой запрос) | **1М** | **0.02 мс** |
| **Чтение/запись из кэша сервера** | **~300k** | **0.05 мс** |
| **READ_ATTRIBUTE** (чтение из БД) | **~20k** |**0.5 мс** |
| **WRITE_ATTRIBUTE** (асинхронная запись в БД) | **~20k** | **0.5 мс** |
| **PING + передача файла 10 МБ** | **~200k** | **~3.5 мс** |

## 🔧 Сборка (C++)

### Зависимости (AlmaLinux / CentOS / Fedora)

```bash
sudo yum groupinstall "Development Tools"
sudo yum install cmake openssl-devel postgresql-devel

Сборка библиотеки и примеров
bash
git clone https://github.com/kamaleksandr/PeeledOrange.git
cd PeeledOrange
mkdir build && cd build
cmake -S . -B build -DBUILD_DEMO=ON
cmake --build build -j$(nproc)

Опции CMake
Опция	По умолчанию	Описание
ENABLE_DEBUG	  OFF	Включить отладочные логи (DEBUG_MODE)
ENABLE_DATABASE	  OFF	Включить поддержку БД (DATABASE_CLIENT)
ENABLE_FILE_ASYNC OFF   Включить асинхронную работу с файлами (FILE_ASYNC)
BUILD_DEMO	  OFF	Собрать демо-сервер (demo_db.cpp)

🏃 Запуск примеров
Echo-сервер (без БД)
bash
./echo_server
cmake -S . -B build -DBUILD_DEMO=ON
Демо с асинхронной БД
bash
./demo_server
cmake -S . -B build -DENABLE_DATABASE=ON
При подключении к БД вызывается afterDBConnect(), результат запроса приходит в onDBResult().

Демо с асинхронной работой с файлами
bash
./file_demo
cmake -S . -B build -DENABLE_FILE_ASYNC=ON
Команда	Описание
echo -n "W" | nc -w 1 localhost 7000 Записать "Hello" в файл
echo -n "R" | nc -w 1 localhost 7000 Прочитать 4 КБ из файла
echo -n "I" | nc -w 1 localhost 7000 Получить размер и CRC

☕ Java клиент
Сборка (в папке client/):

bash
javac *.java
java DemoClient
Пример создания задачи:

java
EavTask task = EavTask.createPing();
ByteBuffer buffer = task.getRequestData();
System.out.println("Packet size: " + buffer.capacity());
📜 Лицензия
MIT / Apache 2.0 (на ваш выбор). См. файл LICENSE.

🍊 Автор
Александр Камышев (@kamaleksandr)

PeeledOrange — потому что хороший код должен быть чистым, как очищенный апельсин.