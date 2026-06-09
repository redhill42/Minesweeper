#pragma once

#include <cstdint>
#include <functional>

namespace minesweeper {

struct Cell {
    int row, col;

    Cell() : row(0), col(0) {}
    Cell(int r, int c) : row(r), col(c) {}

    bool operator==(const Cell& other) const {
        return row == other.row && col == other.col;
    }

    bool operator!=(const Cell& other) const {
        return !(*this == other);
    }

    // Pack into a single uint64_t for use as map key
    uint64_t pack() const {
        return (static_cast<uint64_t>(static_cast<uint32_t>(row)) << 32)
             | static_cast<uint64_t>(static_cast<uint32_t>(col));
    }

    static Cell unpack(uint64_t key) {
        return Cell(
            static_cast<int>(key >> 32),
            static_cast<int>(key & 0xFFFFFFFFULL)
        );
    }
};

} // namespace minesweeper

// Hash specialization for std::unordered_map
namespace std {
    template<>
    struct hash<minesweeper::Cell> {
        size_t operator()(const minesweeper::Cell& c) const {
            return hash<uint64_t>()(c.pack());
        }
    };
}
