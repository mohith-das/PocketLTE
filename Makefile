CXXFLAGS := -std=c++17 -Wall -Wextra -Werror -pedantic -O2 -I.
.PHONY: test detector frames
test: pi frames
	$(CXX) $(CXXFLAGS) tests/core.cpp -o build/core
	./build/core
	$(CXX) $(CXXFLAGS) tests/supervisor.cpp -o build/supervisor
	./build/supervisor
	boards/cardputer_adv/tests/run.sh
	python3 -m unittest discover -s host/analysis
	./build/pocketlte-pi --phone-jsonl > build/phone.jsonl
	python3 tests/record.py
	python3 scripts/preview.py
	python3 tests/pi.py
	python3 tests/web.py
detector:
	./scripts/detector.sh

.PHONY: pi pi-test cardputer
pi: build/pocketlte-pi

build/pocketlte-pi: platforms/rpi/main.cpp platforms/rpi/phone_stream.cpp ui/controller.hpp ui/view.hpp studies/signal.hpp studies/pairs.hpp Makefile
	@mkdir -p build
	$(CXX) $(CXXFLAGS) platforms/rpi/main.cpp platforms/rpi/phone_stream.cpp -o $@

frames:
	@mkdir -p build
	$(CXX) $(CXXFLAGS) tests/ui.cpp -o build/ui
	./build/ui

pi-test: pi frames
	python3 tests/pi.py
	python3 tests/web.py

cardputer:
	idf.py -C firmware -DIDF_TARGET=esp32s3 build
	python3 scripts/check_image.py

.PHONY: pi-web
INTERFACE ?= lo
pi-web:
	python3 web/serve.py --interface "$(INTERFACE)"
