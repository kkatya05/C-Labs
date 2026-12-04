#include <iostream>
#include <vector>
#include <thread>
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
    // Дочерний процесс получает длительность одного запроса.
    if (argc == 3 && std::string(argv[1]) == "worker")
    {
        work(std::stoi(argv[2]));
        return 0;
    }
    int count[3], times[3];
    int loads[] = {25, 15, 1};
    std::cout << "Enter U1 U2 U3: ";
    for (int i = 0; i < 3; i++)
        if (!(std::cin >> count[i]) || count[i] < 0 || count[i] > 1000) return 1;
    std::cout << "Enter T1 T2 T3 in milliseconds: ";
    for (int i = 0; i < 3; i++)
        if (!(std::cin >> times[i]) || times[i] < 1 || times[i] > 10000) return 1;
    std::vector<Request> requests;
    // Все запросы прибыли в момент 0; типы чередуются, пока есть пользователи.
    for (int round = 0; round < 1000; round++)
        for (int type = 0; type < 3; type++)
            if (round < count[type])
            {
                Request r; r.type = type + 1; r.time = times[type]; r.load = loads[type];
                requests.push_back(r);
            }
    char path[MAX_PATH];
    if (GetModuleFileNameA(NULL, path, MAX_PATH) == 0) return 1;
    const char* names[] = {"Sequential", "Processes", "Threads", "Event loop"};
    double serial = 0;
    for (int mode = 0; mode < 4; mode++)
    {
        double start = now(), waitSum = 0, responseSum = 0, weighted = 0;
        if (mode == 0)
        {
            for (int i = 0; i < (int)requests.size(); i++)
            {
                waitSum += now() - start;
                work(requests[i].time);
                responseSum += now() - start;
                weighted += requests[i].time * requests[i].load;
            }
        }
        else
        {
            // Одинаковое ограничение для трех вариантов: до 4 запросов одновременно.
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
                        if (mode == 1)
                            ready = WaitForSingleObject(handles[slot], 0) == WAIT_OBJECT_0;
                        else ready = now() >= end[slot];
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
                        if (mode == 2) threads[slot] = std::thread(work, duration);
                        ids[slot] = next;
                        next++;
                    }
                }
                // Цикл событий не блокируется на каждом запросе отдельно.
                work(1);
            }
        }
        double elapsed = now() - start;
        if (mode == 0) serial = elapsed;
        int n = (int)requests.size();
        std::cout << std::fixed << std::setprecision(2) << names[mode]
                  << ": requests=" << n << " total_ms=" << elapsed
                  << " average_wait_ms=" << (n ? waitSum / n : 0)
                  << " average_response_ms=" << (n ? responseSum / n : 0)
                  << " modeled_cpu_percent=" << (elapsed > 0 ? weighted / elapsed : 0)
                  << " speedup=" << (n > 0 && elapsed > 0 ? serial / elapsed : 0) << '\n';
    }
    return 0;
}

// g++ main.cpp -o main.exe -std=c++11 -pthread
// .\main.exe
