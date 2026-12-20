CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -pedantic -O2 -I.
.PHONY: test detector
test:
	@mkdir -p build
	$(CXX) $(CXXFLAGS) tests/core.cpp -o build/core
	./build/core
	$(CXX) $(CXXFLAGS) tests/supervisor.cpp -o build/supervisor
	./build/supervisor
	$(CXX) $(CXXFLAGS) tests/ui.cpp -o build/ui
	./build/ui
	boards/cardputer_adv/tests/run.sh
	python3 -m unittest discover -s host/analysis
	$(CXX) $(CXXFLAGS) tests/phone_stream.cpp -o build/phone_stream
	./build/phone_stream > build/phone.jsonl
	python3 tests/record.py
	python3 scripts/preview.py
detector:
	./scripts/detector.sh
