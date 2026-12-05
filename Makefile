CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS := -Iinclude
SOURCES := src/main.cpp src/program_loader.cpp src/memory_manager.cpp src/scheduler.cpp src/simulator.cpp \
	include/cpu/cpu.cpp include/cpu/control/control_unit.cpp include/cpu/registers/register_bank.cpp include/cpu/ula/ula.cpp
TARGET := build/simulador

.PHONY: all clean run test benchmark help
all: $(TARGET)

$(TARGET): $(SOURCES) include/model.hpp include/program_loader.hpp include/memory_manager.hpp include/scheduler.hpp include/simulator.hpp include/cpu/cpu.hpp include/cpu/control/control_unit.hpp \
	include/cpu/registers/register_bank.hpp include/cpu/ula/ula.hpp include/cpu/memory_bus.hpp src/defines.hpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(SOURCES) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

test: $(TARGET)
	python3 scripts/smoke_test.py

benchmark: $(TARGET)
	python3 scripts/run_experiments.py

clean:
	rm -rf build results experiments article/figures

help:
	@echo "make                 Compila o simulador"
	@echo "make run             Executa a configuracao padrao"
	@echo "make test            Executa os testes de fumaca"
	@echo "make benchmark       Executa comparacao single-core/multicore e gera graficos"
	@echo "make clean           Remove binarios e resultados"
