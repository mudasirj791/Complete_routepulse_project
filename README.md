# RoutePulse
**Smart Campus & Intercity Ride & Parcel Dispatch Engine** - CS-214 Data Structures & Algorithms (Fall 2026), GIKI

A console application in modern C++ (C++17) where every operational problem is solved with a
purpose-built, hand-written data structure - no `std::vector`, `std::map`, `std::queue` etc. in the core.

## Build & run
```bash
make            # builds ./routepulse
./routepulse    # uses ./data   (or: ./routepulse path/to/data)
make test       # 74 automated checks across all data structures + full workflow
make demo       # replays tests/demo_input.txt (full scripted session)
```
Without make: `g++ -std=c++17 -O2 -o routepulse src/main.cpp`

## Demo accounts (created on first run)
| Role | ID | Password |
|---|---|---|
| Admin | A001 | admin123 |
| Driver | D001 / D002 / D003 | driver123 |
| Passenger | P001 / P002 | pass123 |

## Where each data structure lives
| Concept | File | Used for |
|---|---|---|
| Hash map (chaining, rolling hash) | `include/HashMap.h` | users, plates, active requests, active trip per driver - O(1) |
| Weighted graph + BFS/DFS/Dijkstra | `include/Graph.h` | campus/intercity map, shortest route, ETA |
| Linked queue + binary min-heap | `include/Queues.h` | FIFO dispatch, urgent priority dispatch, Dijkstra, nearest-driver match |
| Doubly linked list, array stack, linked stack | `include/LinkedList_Stack.h` | trip history (browse fwd/back), route back-tracking, admin undo |
| BST, merge sort, quick sort, recursion | `include/Tree_Sort.h` | trip index by id / by fare, leaderboards, zone revenue |
| fstream persistence | `include/FileManager.h` | full state saved/restored |
| Glue (auth, fare, dispatch, admin) | `include/Engine.h` | the `RoutePulse` class |
| CLI | `src/main.cpp` | role-based menus |

## Fare formula
`Fare = 100 + 5 x ETA_min + 40 x Distance_km x ParcelMultiplier` (ride 1.0, parcel 1.25);
urgent bookings pay x1.5 on the total. Drivers keep 80 %, platform 20 %.

## Team workflow (GitHub)
Suggested split - commit in small steps over several weeks:
1. Graph / Dijkstra (`Graph.h`)  2. HashMap / Auth / File I/O (`HashMap.h`, `FileManager.h`)
3. Queues / Heaps / DLL (`Queues.h`, `LinkedList_Stack.h`)  4. BST / Sorting / Stacks / CLI (`Tree_Sort.h`, `main.cpp`)
