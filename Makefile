CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra -Wpedantic -Werror
.PHONY: test clean
shelf-life-allocation: allocate.cpp
	$(CXX) $(CXXFLAGS) $< -o $@
test: shelf-life-allocation
	python3 test_cli.py
clean:
	rm -f shelf-life-allocation
