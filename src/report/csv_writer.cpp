/* Escritura de tablas numéricas en CSV para las gráficas del informe.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #54, ver include/report/csv_writer.h.
 */

/**
 * @file csv_writer.cpp
 * @brief Implementation of the CSV writer.
 */

#include "report/csv_writer.h"

#include <array>
#include <charconv>
#include <fstream>
#include <stdexcept>

namespace report {

namespace {

/// Room for the longest shortest-round-trip text of a double.
constexpr std::size_t NUMBER_CHARS = 32;

/// Shortest text that reads back as the same double, with a decimal point.
void append_number(std::string& out, double value) {
  std::array<char, NUMBER_CHARS> buffer{};
  const auto result =
      std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
  out.append(buffer.data(), result.ptr);
}

}  // namespace

std::string to_csv(const csv_table& table) {
  std::string out;
  for (std::size_t c = 0; c < table.header.size(); ++c) {
    out += (c == 0 ? "" : ",") + table.header[c];
  }
  out += '\n';
  for (const std::vector<double>& row : table.rows) {
    if (row.size() != table.header.size()) {
      throw std::invalid_argument("report: row and header differ in size");
    }
    for (std::size_t c = 0; c < row.size(); ++c) {
      if (c > 0) {
        out += ',';
      }
      append_number(out, row[c]);
    }
    out += '\n';
  }
  return out;
}

bool write_csv(const std::filesystem::path& path, const csv_table& table) {
  std::ofstream file(path, std::ios::out | std::ios::trunc);
  if (!file) {
    return false;
  }
  file << to_csv(table);
  file.flush();
  return static_cast<bool>(file);
}

}  // namespace report
