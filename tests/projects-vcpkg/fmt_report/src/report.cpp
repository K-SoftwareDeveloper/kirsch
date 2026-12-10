#include "report.hpp"

#include <fmt/format.h>

std::string money(double amount) {
    return fmt::format("{:.2f} 円", amount);
}

std::string table_row(const std::string& name, int count, double price) {
    return fmt::format("{:<8}{:>4}{:>10.2f}", name, count, price);
}
