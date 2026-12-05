#ifndef CPU_MEMORY_BUS_HPP
#define CPU_MEMORY_BUS_HPP

#include <cstdint>

/**
 * Interface de barramento usada pela CPU modular.
 * No OperationalSystem original, a UC acessava LerMemoria/EscreverMemoria.
 * Nesta extensão, o barramento é injetado por ciclo para permitir que cada
 * processo tenha um espaço virtual próprio, mantendo a RAM física compartilhada.
 */
class MemoryBus {
public:
    virtual ~MemoryBus() = default;
    virtual std::uint16_t read(std::uint16_t address) = 0;
    virtual void write(std::uint16_t address, std::uint16_t value) = 0;
};

#endif // CPU_MEMORY_BUS_HPP
