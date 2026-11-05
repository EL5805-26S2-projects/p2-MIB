/**
 * @file test_backend_selection.cpp
 * @brief Unit tests of the command-line selection of the audio backend.
 * @version v0.1.0
 *
 * Copyright (C) 2026  Pablo Alvarado
 * EL5805 Procesamiento Digital de Señales
 * Escuela de Ingeniería Electrónica
 * Tecnológico de Costa Rica
 */

#include <gtest/gtest.h>

#include <boost/program_options.hpp>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

#include "backends/backend_selection.h"

namespace {

namespace po = boost::program_options;

po::variables_map parse(std::vector<std::string> args) {
  po::options_description desc;
  dsp::add_backend_options(desc);
  args.insert(args.begin(), "test");
  std::vector<const char*> argv;
  for (const std::string& a : args) {
    argv.push_back(a.c_str());
  }
  po::variables_map vm;
  po::store(
      po::parse_command_line(static_cast<int>(argv.size()), argv.data(), desc),
      vm);
  po::notify(vm);
  return vm;
}

TEST(BackendSelectionTest, CountsTheBackendFlags) {
  EXPECT_EQ(dsp::backend_flags_given(parse({})), 0);
  EXPECT_EQ(dsp::backend_flags_given(parse({"--jack"})), 1);
  EXPECT_EQ(dsp::backend_flags_given(parse({"-j", "--alsa"})), 2);
}

TEST(BackendSelectionTest, NeedsExactlyOneBackend) {
  std::string name;
  EXPECT_THROW((void)dsp::make_backend(parse({}), name), std::runtime_error);
  EXPECT_THROW((void)dsp::make_backend(parse({"--jack", "--alsa"}), name),
               std::runtime_error);
}

#ifdef HAVE_ALSA
TEST(BackendSelectionTest, BuildsTheAlsaBackendForItsDevice) {
  // Constructing the backend opens nothing, so no sound card is needed.
  std::string name;
  const auto backend =
      dsp::make_backend(parse({"--alsa", "--device", "null"}), name);
  ASSERT_NE(backend, nullptr);
  EXPECT_EQ(name, "ALSA");
}
#endif

#ifdef HAVE_JACK
TEST(BackendSelectionTest, QueriesTheRateOfTheJackServer) {
  ::setenv("JACK_NO_START_SERVER", "1", 1);
  std::string name;
  const auto backend = dsp::make_backend(parse({"--jack"}), name);
  try {
    EXPECT_GT(dsp::query_sample_rate(*backend, "pds_test_rate"), 0u);
  } catch (const std::runtime_error&) {
    GTEST_SKIP() << "no JACK server running";
  }
}
#endif

}  // namespace
