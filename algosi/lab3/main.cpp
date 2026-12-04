#include <iostream>
#include <vector>
#include <queue>
#include <fstream>
#include <iomanip>
#include <string>

const int POINT_COUNT = 53;

struct Road
{
    int from, to, capacity, speed, travelTime;
};
struct Car
{
    int start;
    std::vector<int> route;
};
struct Stats
{
    int peak = 0;
    int high = 0;
    int longest = 0;
    int current = 0;
    int firstHigh = -1;
    int clear = -1;
};

void addRoad(std::vector<Road>& roads, int a, int b, bool bridge, int travelTime)
{
    Road r;
    r.from = a; r.to = b;
    r.travelTime = travelTime;
    r.capacity = bridge ? 40 : 60;
    r.speed = bridge ? 4 : 12;
    roads.push_back(r);
    r.from = b; r.to = a;
    roads.push_back(r);
}

std::vector<int> findRoute(const std::vector<Road>& roads, int from, int to)
{
    const int INF = 1000000000;
    std::vector<int> distance(POINT_COUNT + 1, INF);
    std::vector<int> prev(POINT_COUNT + 1, -1);
    std::vector<bool> used(POINT_COUNT + 1, false);
    distance[from] = 0;

    // Дейкстра: выбираем непроверенную точку с минимальным временем пути.
    for (int step = 0; step < POINT_COUNT; step++)
    {
        int v = -1;
        for (int j = 1; j <= POINT_COUNT; j++)
        {
            if (!used[j] && (v == -1 || distance[j] < distance[v]))
                v = j;
        }
        if (v == -1 || distance[v] == INF) break;
        used[v] = true;
        if (v == to) break;

        for (int i = 0; i < (int)roads.size(); i++)
        {
            if (roads[i].from == v)
            {
                int next = roads[i].to;
                int value = distance[v] + roads[i].travelTime;
                if (!used[next] && value < distance[next])
                {
                    distance[next] = value;
                    prev[next] = i;
                }
            }
        }
    }
    std::vector<int> reverse, result;
    if (prev[to] == -1) return result;
    while (to != from)
    {
        int e = prev[to]; reverse.push_back(e); to = roads[e].from;
    }
    for (int i = (int)reverse.size() - 1; i >= 0; i--)
        result.push_back(reverse[i]);
    return result;
}

bool simulate(std::vector<Road> roads, bool improve)
{
    if (improve)
        for (int e = 0; e < (int)roads.size(); e++)
            if (roads[e].speed == 4) roads[e].speed = 8;

    int sources[] = {1, 3, 10, 15, 18, 22};
    int targets[] = {44, 42, 35, 40, 37, 32};
    std::vector<Car> cars;
    for (int t = 0; t < 720; t++)
    {
        bool morning = t < 120;
        bool evening = t >= 600;
        int count = (morning || evening) ? 3 : 1;
        for (int pair = 0; pair < 6; pair++)
        {
            int a = evening ? targets[pair] : sources[pair];
            int b = evening ? sources[pair] : targets[pair];
            std::vector<int> route = findRoute(roads, a, b);
            if (route.empty()) { std::cerr << "No route\n"; return false; }
            for (int j = 0; j < count; j++)
            {
                Car car; car.start = t; car.route = route;
                cars.push_back(car);
            }
        }
    }

    std::vector<std::queue<int> > queues(roads.size());
    std::vector<std::queue<int> > waiting(roads.size());
    std::vector<int> position(cars.size(), 0);
    std::vector<int> readyAt(cars.size(), 0);
    std::vector<Stats> stats(roads.size());
    int next = 0, finished = 0, t = 0;
    long long totalTime = 0;
    int maxWaiting = 0;
    while (finished < (int)cars.size())
    {
        // Места считаются на начало минуты. Ушедшие освободят их на следующей.
        std::vector<int> free(roads.size());
        std::vector<std::vector<int> > arrivals(roads.size());
        for (int e = 0; e < (int)roads.size(); e++)
            free[e] = roads[e].capacity - (int)queues[e].size();
        int moved = 0;
        bool stillTravelling = false;
        // Меняем первый проверяемый участок, чтобы не отдавать ему постоянный приоритет.
        for (int offset = 0; offset < (int)roads.size(); offset++)
        {
            int e = (t + offset) % roads.size();
            for (int k = 0; k < roads[e].speed && !queues[e].empty(); k++)
            {
                int id = queues[e].front();
                if (t < readyAt[id])
                {
                    stillTravelling = true;
                    break;
                }
                int pos = position[id] + 1;
                if (pos < (int)cars[id].route.size())
                {
                    int destination = cars[id].route[pos];
                    // Первая машина ждет, обгон внутри очереди не моделируется.
                    if (free[destination] == 0) break;
                    free[destination]--;
                    arrivals[destination].push_back(id);
                    readyAt[id] = t + roads[destination].travelTime;
                }
                else
                {
                    finished++;
                    totalTime += t - cars[id].start;
                }
                queues[e].pop();
                position[id]++;
                moved++;
            }
        }
        for (int e = 0; e < (int)roads.size(); e++)
            for (int j = 0; j < (int)arrivals[e].size(); j++)
                queues[e].push(arrivals[e][j]);
        while (next < (int)cars.size() && cars[next].start == t)
        {
            waiting[cars[next].route[0]].push(next);
            next++;
        }
        int outside = 0;
        for (int e = 0; e < (int)roads.size(); e++)
        {
            // Новые машины ждут вне дорожной сети, если на первом участке нет места.
            while (!waiting[e].empty() && free[e] > 0)
            {
                int id = waiting[e].front();
                queues[e].push(id);
                readyAt[id] = t + roads[e].travelTime;
                waiting[e].pop();
                free[e]--;
                moved++;
            }
            outside += waiting[e].size();
        }
        if (outside > maxWaiting) maxWaiting = outside;
        int onRoads = 0;
        for (int e = 0; e < (int)roads.size(); e++)
        {
            if ((int)queues[e].size() > roads[e].capacity)
            {
                std::cerr << "Capacity exceeded\n";
                return false;
            }
            onRoads += queues[e].size();
        }
        if (onRoads + outside + finished != next)
        {
            std::cerr << "Car count mismatch\n";
            return false;
        }
        // Полные циклы очередей могут заблокировать движение. Не скрываем это.
        if (t >= 720 && moved == 0 && !stillTravelling && finished < (int)cars.size())
        {
            std::cerr << "Gridlock: " << onRoads << " cars on roads, "
                      << outside << " waiting outside\n";
            return false;
        }
        for (int e = 0; e < (int)roads.size(); e++)
        {
            int size = (int)queues[e].size();
            if (size > stats[e].peak) stats[e].peak = size;
            if (size * 100 > roads[e].capacity * 90)
            {
                if (stats[e].firstHigh == -1) stats[e].firstHigh = t;
                stats[e].high++; stats[e].current++;
                if (stats[e].current > stats[e].longest)
                    stats[e].longest = stats[e].current;
            }
            else stats[e].current = 0;
            // Последний переход к пустой очереди после первого затора.
            if (stats[e].firstHigh >= 0 && size == 0 && stats[e].clear == -1)
                stats[e].clear = t;
            if (size > 0) stats[e].clear = -1;
        }
        t++;
    }
    std::vector<int> order;
    for (int e = 0; e < (int)roads.size(); e++) order.push_back(e);
    // Сортировка вставками по максимальному проценту нагрузки.
    for (int i = 1; i < (int)order.size(); i++)
    {
        int value = order[i], j = i - 1;
        while (j >= 0 && stats[order[j]].peak * roads[value].capacity <
               stats[value].peak * roads[order[j]].capacity)
        { order[j + 1] = order[j]; j--; }
        order[j + 1] = value;
    }
    std::string name = improve ? "improved" : "base";
    std::ofstream file(name + ".csv");
    file << "road_id,direction_id,from,to,peak_cars,peak_percent,high_minutes,longest_high,first_high,final_clear,drain_after_1900\n";
    for (int i = 0; i < (int)order.size(); i++)
    {
        int e = order[i]; Stats s = stats[e];
        int drain = s.firstHigh < 0 ? 0 : (s.clear > 720 ? s.clear - 720 : 0);
        file << e / 2 + 1 << ',' << e + 1 << ',' << roads[e].from << ',' << roads[e].to << ',' << s.peak << ','
             << 100.0 * s.peak / roads[e].capacity << ',' << s.high << ','
             << s.longest << ',' << s.firstHigh << ',' << s.clear << ',' << drain << '\n';
        if (i < 10)
            std::cout << "R" << e / 2 + 1 << " (D" << e + 1 << ") " << roads[e].from << " -> " << roads[e].to
                      << " cars=" << s.peak << " load=" << 100.0 * s.peak / roads[e].capacity
                      << "% high=" << s.high << " min drain=" << drain << " min\n";
    }
    std::cout << name << ": completed=" << finished << '/' << cars.size()
              << " average_trip=" << (double)totalTime / finished
              << " min final_minute=" << t - 1 << " max_waiting_outside=" << maxWaiting << "\n";
    return true;
}

int main()
{
    std::ifstream file("roads.txt");
    if (!file) { std::cout << "Cannot open roads.txt\n"; return 1; }
    std::vector<Road> roads;
    int a, b, bridge, travelTime;
    while (file >> a >> b >> bridge >> travelTime)
    {
        if (a < 1 || a > POINT_COUNT || b < 1 || b > POINT_COUNT || a == b || travelTime < 1 || travelTime > 60)
            return 1;
        addRoad(roads, a, b, bridge != 0, travelTime);
    }
    if (roads.empty()) return 1;
    if (!simulate(roads, false)) return 1;
    if (!simulate(roads, true)) return 1;
    return 0;
}

// g++ main.cpp -o main.exe -std=c++11
// .\main.exe
