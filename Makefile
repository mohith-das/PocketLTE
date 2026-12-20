CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -pedantic -O2 -I.
.PHONY: test detector
test:
	@mkdir -p build
	$(CXX) $(CXXFLAGS) tests/core.cpp -o build/core
	./build/core
detector:
	./scripts/detector.sh
