BUILD ?= build
FILE ?= examples/sum.sy

.PHONY: build test tokens ast clean
build:
	@cmake -S . -B $(BUILD) -DCMAKE_BUILD_TYPE=Debug
	@cmake --build $(BUILD) --parallel

test: build
	ctest --test-dir $(BUILD) --output-on-failure

tokens: build
	@$(BUILD)/minic --dump-tokens "$(FILE)"

ast: build
	@$(BUILD)/minic --dump-ast "$(FILE)"

clean:
	cmake --build $(BUILD) --target clean
