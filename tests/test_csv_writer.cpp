/* Pruebas de la escritura de CSV del informe.
 *
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: Isaac Vanderlucht
 * Razón guía: #54. Encabezado y filas, punto decimal aunque el locale use
 * coma, ida y vuelta exacta de los double y error con una ruta que no se
 * puede escribir.
 */

#include <gtest/gtest.h>

#include <charconv>
#include <clocale>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "report/csv_writer.h"

namespace {

TEST(ReportCsvWriter, HeaderAndRows) {
  const report::csv_table table{{"f_hz", "db"}, {{1.5, -2.0}, {0.25, 1e-7}}};
  EXPECT_EQ(report::to_csv(table), "f_hz,db\n1.5,-2\n0.25,1e-07\n");
}

TEST(ReportCsvWriter, DoublesReadBackExactly) {
  const double value = 0.1 + 0.2;
  const std::string text = report::to_csv({{"x"}, {{value}}});
  const std::string number = text.substr(2, text.size() - 3);
  double parsed = 0.0;
  std::from_chars(number.data(), number.data() + number.size(), parsed);
  EXPECT_EQ(parsed, value);
}

TEST(ReportCsvWriter, DecimalPointUnderACommaLocale) {
  if (std::setlocale(LC_ALL, "es_CR.UTF-8") == nullptr &&
      std::setlocale(LC_ALL, "de_DE.UTF-8") == nullptr) {
    GTEST_SKIP() << "no locale with a decimal comma is installed";
  }
  const std::string text = report::to_csv({{"x"}, {{1.5}}});
  std::setlocale(LC_ALL, "C");
  EXPECT_EQ(text, "x\n1.5\n");
}

TEST(ReportCsvWriter, RowOfAnotherSizeThrows) {
  EXPECT_THROW(static_cast<void>(report::to_csv({{"a", "b"}, {{1.0}}})),
               std::invalid_argument);
}

TEST(ReportCsvWriter, WritesTheFile) {
  const auto path =
      std::filesystem::temp_directory_path() / "pds_report_csv_writer_test.csv";
  const report::csv_table table{{"a"}, {{3.0}}};
  ASSERT_TRUE(report::write_csv(path, table));
  std::ifstream file(path);
  std::stringstream content;
  content << file.rdbuf();
  EXPECT_EQ(content.str(), report::to_csv(table));
  std::filesystem::remove(path);
}

TEST(ReportCsvWriter, UnwritablePathFails) {
  EXPECT_FALSE(report::write_csv("/nonexistent-pds-dir/a.csv", {{"a"}, {}}));
}

}  // namespace
