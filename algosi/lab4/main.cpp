#include <iostream>
#include <vector>
#include <thread>
#include <future>
#include <chrono>
#include <iomanip>
#include <string>
#include <windows.h>

struct Request
{
    int type;
    int time;
    int load;
};
void work(int time)
{
    // Моделируем длительность обработки, а не реальную загрузку процессора.
    std::this_thread::sleep_for(std::chrono::milliseconds(time));
}
double now()
{
    return std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

int main(int argc, char* argv[])
{
    // ============================================================
    // ПРОЦЕССЫ: РЕЖИМ ДОЧЕРНЕЙ КОПИИ ПРОГРАММЫ
    // Родитель запускает: main.exe worker <время в миллисекундах>.
    // Эта копия выполняет только один запрос и завершается.
    // ============================================================
    if (argc == 3 && std::string(argv[1]) == "worker")
    {
        work(std::stoi(argv[2]));
        return 0;
    }
    std::cout << "Lab 4: request processing" << std::endl;
    int count[3], times[3];
    int loads[] = {25, 15, 1};
    std::cout << "Enter U1 U2 U3 (0-1000 each, example: 4 4 4): " << std::flush;
    for (int i = 0; i < 3; i++)
        if (!(std::cin >> count[i]) || count[i] < 0 || count[i] > 1000)
        {
            std::cerr << "Invalid count. Enter three integers from 0 to 1000 separated by spaces." << std::endl;
            return 1;
        }
    std::cout << "Enter T1 T2 T3 in milliseconds (1-10000 each, example: 100 60 20): " << std::flush;
    for (int i = 0; i < 3; i++)
        if (!(std::cin >> times[i]) || times[i] < 1 || times[i] > 10000)
        {
            std::cerr << "Invalid time. Enter three integers from 1 to 10000 milliseconds." << std::endl;
            return 1;
        }
    std::vector<Request> requests;
    // Все запросы прибыли в момент 0; типы чередуются, пока есть пользователи.
    for (int round = 0; round < 1000; round++)
        for (int type = 0; type < 3; type++)
            if (round < count[type])
            {
                Request r; r.type = type + 1; r.time = times[type]; r.load = loads[type];
                requests.push_back(r);
            }
    long long expected = 0;
    for (int i = 0; i < 3; i++) expected += (long long)count[i] * times[i];
    std::cout << "Requests: " << requests.size()
              << ". Sequential processing will take at least " << expected / 1000.0
              << " seconds. Then the other three modes will run." << std::endl;
    char path[MAX_PATH];
    if (GetModuleFileNameA(NULL, path, MAX_PATH) == 0)
    {
        std::cerr << "Cannot determine executable path: " << GetLastError() << std::endl;
        return 1;
    }
    const char* names[] = {"Sequential", "Processes", "Threads", "std::async"};
    double serial = 0;
    double totalTimes[4] = {0, 0, 0, 0};
    for (int mode = 0; mode < 4; mode++)
    {
        std::cout << "\nStarting " << names[mode] << "..." << std::endl;
        double start = now(), waitSum = 0, responseSum = 0, weighted = 0;
        double lastProgress = start;
        // ============================================================
        // МЕТОД 1: ПОСЛЕДОВАТЕЛЬНАЯ ОБРАБОТКА
        // Один запрос заканчивается, затем начинается следующий.
        // ============================================================
        if (mode == 0)
        {
            for (int i = 0; i < (int)requests.size(); i++)
            {
                waitSum += now() - start;
                work(requests[i].time);
                responseSum += now() - start;
                weighted += requests[i].time * requests[i].load;
                if (now() - lastProgress >= 1000)
                {
                    std::cout << "Completed " << i + 1 << '/' << requests.size() << std::endl;
                    lastProgress = now();
                }
            }
        }
        // ============================================================
        // МЕТОД 4: std::async / std::future — БЕЗ ЛИМИТА ЧЕТЫРЕ
        // Сначала запускаем все запросы, затем проверяем их завершение.
        // ============================================================
        else if (mode == 3)
        {
            std::vector<std::future<void> > futures(requests.size());
            try
            {
                for (int i = 0; i < (int)requests.size(); i++)
                {
                    waitSum += now() - start;
                    weighted += requests[i].time * requests[i].load;
                    futures[i] = std::async(std::launch::async, work, requests[i].time);
                }
                int completed = 0;
                while (completed < (int)requests.size())
                {
                    for (int i = 0; i < (int)futures.size(); i++)
                    {
                        if (futures[i].valid() &&
                            futures[i].wait_for(std::chrono::milliseconds(0)) == std::future_status::ready)
                        {
                            futures[i].get();
                            responseSum += now() - start;
                            completed++;
                        }
                    }
                    if (now() - lastProgress >= 1000)
                    {
                        std::cout << "Completed " << completed << '/' << requests.size() << std::endl;
                        lastProgress = now();
                    }
                    if (completed < (int)requests.size()) work(1);
                }
            }
            catch (const std::exception& error)
            {
                std::cerr << "Async processing failed: " << error.what() << std::endl;
                return 1;
            }
        }
        else
        {
            // ============================================================
            // ОБЩИЙ ДИСПЕТЧЕР МЕТОДОВ 2 И 3
            // До четырех активных запросов. Освободилось место — берем следующий.
            // ============================================================
            int ids[4] = {-1, -1, -1, -1};
            HANDLE handles[4] = {NULL, NULL, NULL, NULL};
            std::thread threads[4];
            double end[4] = {0, 0, 0, 0};
            int next = 0, completed = 0;
            while (completed < (int)requests.size())
            {
                for (int slot = 0; slot < 4; slot++)
                {
                    if (ids[slot] != -1)
                    {
                        bool ready;
                        // МЕТОД 2: проверяем, завершилась ли дочерняя программа.
                        if (mode == 1)
                            ready = WaitForSingleObject(handles[slot], 0) == WAIT_OBJECT_0;
                        // МЕТОД 3: после срока обработки подтверждаем завершение через join.
                        else
                            ready = now() >= end[slot];
                        if (ready)
                        {
                            if (mode == 1) CloseHandle(handles[slot]);
                            if (mode == 2) threads[slot].join();
                            responseSum += now() - start;
                            ids[slot] = -1;
                            completed++;
                        }
                    }
                    if (ids[slot] == -1 && next < (int)requests.size())
                    {
                        int duration = requests[next].time;
                        waitSum += now() - start;
                        weighted += duration * requests[next].load;
                        end[slot] = now() + duration;
                        // ====================================================
                        // МЕТОД 2: ПРОЦЕССЫ — CreateProcess
                        // Запускаем отдельную копию этого exe с аргументом worker.
                        // pi.hProcess нужен родителю для проверки завершения.
                        // ====================================================
                        if (mode == 1)
                        {
                            std::string command = "\"" + std::string(path) + "\" worker " + std::to_string(duration);
                            std::vector<char> buffer(command.begin(), command.end());
                            buffer.push_back('\0');
                            STARTUPINFOA si = {};
                            PROCESS_INFORMATION pi = {};
                            si.cb = sizeof(si);
                            if (!CreateProcessA(path, buffer.data(), NULL, NULL, FALSE,
                                CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
                            {
                                std::cerr << "Cannot start process: " << GetLastError() << '\n';
                                for (int s = 0; s < 4; s++)
                                    if (ids[s] != -1) { WaitForSingleObject(handles[s], INFINITE); CloseHandle(handles[s]); }
                                return 1;
                            }
                            handles[slot] = pi.hProcess;
                            CloseHandle(pi.hThread);
                        }
                        // ====================================================
                        // МЕТОД 3: ПОТОКИ — std::thread
                        // Функция work выполняется в потоке внутри этой программы.
                        // ====================================================
                        if (mode == 2) threads[slot] = std::thread(work, duration);
                        ids[slot] = next;
                        next++;
                    }
                }
                if (now() - lastProgress >= 1000)
                {
                    std::cout << "Completed " << completed << '/' << requests.size() << std::endl;
                    lastProgress = now();
                }
                // Небольшая пауза между проверками завершения запросов.
                work(1);
            }
        }
        double elapsed = now() - start;
        totalTimes[mode] = elapsed;
        if (mode == 0) serial = elapsed;
        int n = (int)requests.size();
        std::cout << std::fixed << std::setprecision(2) << names[mode]
                  << ": requests=" << n << " total_ms=" << elapsed
                  << " average_wait_ms=" << (n ? waitSum / n : 0)
                  << " average_response_ms=" << (n ? responseSum / n : 0)
                  << " modeled_cpu_percent=" << (elapsed > 0 ? weighted / elapsed : 0)
                  << " speedup=" << (n > 0 && elapsed > 0 ? serial / elapsed : 0) << std::endl;
    }
    // ============================================================
    // СРАВНЕНИЕ ВРЕМЕНИ ВСЕХ ЧЕТЫРЕХ МЕТОДОВ
    // ============================================================
    std::cout << "\nTIME COMPARISON (same requests in all modes)\n";
    std::cout << std::left << std::setw(18) << "Mode"
              << std::right << std::setw(16) << "Total time, ms"
              << std::setw(14) << "Speedup" << '\n';
    for (int mode = 0; mode < 4; mode++)
    {
        std::cout << std::left << std::setw(18) << names[mode]
                  << std::right << std::fixed << std::setprecision(2)
                  << std::setw(16) << totalTimes[mode];
        if (!requests.empty() && totalTimes[mode] > 0)
            std::cout << std::setw(14) << totalTimes[0] / totalTimes[mode];
        else
            std::cout << std::setw(14) << "n/a";
        std::cout << '\n';
    }
    std::cout << "Concurrency: processes/threads <= 4; async has no four-request limit.\n"
              << "Total time: from mode start until all requests finish.\n"
              << "Speedup: sequential time / mode time. Higher than 1 means faster."
              << std::endl;
    return 0;
}

// g++ main.cpp -o main.exe -std=c++11 -pthread
// .\main.exe
