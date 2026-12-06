# RoutePulse build file  (works with g++ / MinGW / Linux / macOS)
CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2

all: routepulse

routepulse: src/main.cpp include/*.h
	$(CXX) $(CXXFLAGS) -o routepulse src/main.cpp

test: tests/test_all.cpp include/*.h
	$(CXX) $(CXXFLAGS) -o test_all tests/test_all.cpp
	./test_all

demo: routepulse
	rm -rf /tmp/rp_demo && mkdir -p /tmp/rp_demo
	./routepulse /tmp/rp_demo --echo < tests/demo_input.txt

clean:
	rm -f routepulse test_all
