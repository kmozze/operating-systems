BUILD := build

.PHONY: all test clean

all:
	cmake -S . -B $(BUILD)
	cmake --build $(BUILD)

test: all
	cd $(BUILD) && ctest --output-on-failure

clean:
	rm -rf $(BUILD) host_*
