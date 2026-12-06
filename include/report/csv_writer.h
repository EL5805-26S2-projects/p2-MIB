/* Escritura de tablas numéricas en CSV para las gráficas del informe.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #54. pgfplots lee los datos de las gráficas desde CSV y
 * necesita punto decimal; std::to_chars no depende del locale, que la
 * aplicación fija en es_CR.
 */

/**
 * @file csv_writer.h
 * @brief Numeric tables written as CSV with a locale-independent format.
 */

#ifndef REPORT_CSV_WRITER_H
#define REPORT_CSV_WRITER_H

#include <filesystem>
#include <string>
#include <vector>

namespace report {

/// @brief A table of numbers with named columns.
struct csv_table {
  std::vector<std::string> header;
  std::vector<std::vector<double>> rows;
};

/**
 * @brief The text of @p table: the header and one line per row, comma
 *        separated, numbers with a decimal point and enough digits to
 *        recover the double.
 * @throws std::invalid_argument if a row and the header differ in size.
 */
[[nodiscard]] std::string to_csv(const csv_table& table);

/**
 * @brief Writes to_csv(@p table) to @p path.
 * @return False if the file could not be written.
 */
[[nodiscard]] bool write_csv(const std::filesystem::path& path,
                             const csv_table& table);

}  // namespace report

#endif  // REPORT_CSV_WRITER_H
