# file-class 优化参考实现（POSIX）
# g++ < 9 需要附加 -lstdc++fs
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
LDFLAGS  ?=

SOURCES = fs_core.cpp fs_hash.cpp fs_text.cpp file2.cpp main.cpp
HEADERS = fs_core.h fs_hash.h fs_text.h file2.h file2_action.h

file2: $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ $(SOURCES) $(LDFLAGS)

clean:
	rm -f file2 *.o
