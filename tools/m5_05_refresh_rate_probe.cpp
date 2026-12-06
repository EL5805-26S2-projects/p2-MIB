/* Medidor de cuadros recibidos por las tres vistas desde los enlaces de GUI.
 *
 * Generado por: Codex (OpenAI)
 * Guiado por: Mariano Mora
 * Razón guía: cuantificar NFR-3 con el mismo sondeo de enlaces y período que
 *   usan las vistas, manteniendo los instrumentos fuera de Qt.
 */

#include <QCoreApplication>
#include <QTimer>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "acquisition/frame_queue.h"
#include "app/instrument_worker.h"
#include "app/scope_link.h"
#include "app/spectrogram_link.h"
#include "app/spectrum_link.h"
#include "instruments/factory.h"

namespace {

using clock_type = std::chrono::steady_clock;
constexpr auto POLL_PERIOD = std::chrono::milliseconds(33);
constexpr auto SUMMARY_PERIOD = std::chrono::seconds(1);
constexpr std::size_t DEFAULT_WARMUP_SECONDS = 3;

struct rate_summary {
  std::size_t count = 0;
  std::size_t minimum = std::numeric_limits<std::size_t>::max();
  std::size_t maximum = 0;
  std::uint64_t sum = 0;

  void add(std::size_t rate) {
    ++count;
    minimum = std::min(minimum, rate);
    maximum = std::max(maximum, rate);
    sum += rate;
  }

  [[nodiscard]] double average() const {
    return count == 0 ? 0.0 : static_cast<double>(sum) / count;
  }
};

int parse_positive(const char* value, const char* name) {
  const int parsed = std::stoi(value);
  if (parsed <= 0) {
    throw std::invalid_argument(std::string(name) + " must be positive");
  }
  return parsed;
}

}  // namespace

int main(int argc, char* argv[]) {
  if (argc != 4) {
    std::cerr << "Usage: m5_05_refresh_rate_probe SAMPLE_RATE_HZ DURATION_S "
                 "OUTPUT.csv\n";
    return 2;
  }

  try {
    const auto sample_rate =
        static_cast<std::size_t>(parse_positive(argv[1], "sample rate"));
    const auto duration_seconds =
        static_cast<std::size_t>(parse_positive(argv[2], "duration"));
    if (sample_rate < 8000 || sample_rate > 384000) {
      throw std::invalid_argument(
          "sample rate must be between 8 kHz and 384 kHz");
    }

    QCoreApplication application(argc, argv);
    std::ofstream csv(argv[3], std::ios::out | std::ios::trunc);
    if (!csv) {
      throw std::runtime_error("cannot open output CSV");
    }
    csv << "elapsed_s,scope_fps,analyzer_fps,spectrogram_fps,"
           "queue_dropped_frames\n";

    auto queue = std::make_shared<acquisition::frame_queue>(sample_rate / 2);
    auto scope_link = std::make_shared<app::scope_link>();
    auto spectrum_link = std::make_shared<app::spectrum_link>();
    auto spectrogram_link = std::make_shared<app::spectrogram_link>();
    app::instrument_worker worker(queue,
                                  {instruments::make_oscilloscope(),
                                   instruments::make_spectrum_analyzer(),
                                   instruments::make_spectrogram()},
                                  app::instrument_worker::DEFAULT_CHUNK_FRAMES,
                                  scope_link, spectrum_link, spectrogram_link);
    worker.start(static_cast<double>(sample_rate));

    const std::size_t block_frames =
        std::max<std::size_t>(1, sample_rate / 200);
    std::vector<float> block_a(block_frames);
    std::vector<float> block_b(block_frames);
    std::atomic<bool> producing{true};
    std::atomic<std::size_t> rejected_blocks{0};
    std::thread producer([&] {
      const double phase_step =
          2.0 * std::acos(-1.0) * 1000.0 / static_cast<double>(sample_rate);
      std::uint64_t sample_index = 0;
      const auto block_period =
          std::chrono::duration_cast<clock_type::duration>(
              std::chrono::duration<double>(static_cast<double>(block_frames) /
                                            sample_rate));
      auto next = clock_type::now();
      while (producing.load(std::memory_order_relaxed)) {
        for (std::size_t i = 0; i < block_frames; ++i, ++sample_index) {
          const float sample = static_cast<float>(
              0.1 * std::sin(phase_step * static_cast<double>(sample_index)));
          block_a[i] = sample;
          block_b[i] = 0.5F * sample;
        }
        if (!queue->push(block_a, block_b)) {
          rejected_blocks.fetch_add(1, std::memory_order_relaxed);
        }
        next += block_period;
        std::this_thread::sleep_until(next);
      }
    });

    std::array<std::size_t, 3> current{};
    std::array<rate_summary, 3> summary{};
    auto started = clock_type::now();
    std::size_t elapsed_seconds = 0;
    const auto poll = [&](std::size_t index, auto& link) {
      auto current_link = link;
      QTimer* timer = new QTimer(&application);
      timer->setInterval(POLL_PERIOD);
      QObject::connect(timer, &QTimer::timeout, &application,
                       [&current, index, current_link] {
                         if (current_link->update_frame()) {
                           ++current[index];
                         }
                       });
      timer->start();
    };
    poll(0, scope_link);
    poll(1, spectrum_link);
    poll(2, spectrogram_link);

    QTimer summary_timer;
    summary_timer.setInterval(SUMMARY_PERIOD);
    QObject::connect(&summary_timer, &QTimer::timeout, &application, [&] {
      ++elapsed_seconds;
      const auto now = clock_type::now();
      const double elapsed =
          std::chrono::duration<double>(now - started).count();
      const auto rates = current;
      current.fill(0);
      if (elapsed_seconds > DEFAULT_WARMUP_SECONDS) {
        for (std::size_t i = 0; i < rates.size(); ++i) {
          summary[i].add(rates[i]);
        }
        csv << elapsed_seconds << ',' << rates[0] << ',' << rates[1] << ','
            << rates[2] << ','
            << rejected_blocks.load(std::memory_order_relaxed) << '\n';
        csv.flush();
      }
      if (elapsed >= static_cast<double>(duration_seconds)) {
        producing.store(false, std::memory_order_relaxed);
        producer.join();
        worker.stop();
        summary_timer.stop();
        application.quit();
      }
    });
    summary_timer.start();
    application.exec();

    constexpr std::array<std::size_t, 3> minimum_required{20, 10, 20};
    constexpr std::array<const char*, 3> names{
        "oscilloscope", "spectrum_analyzer", "spectrogram"};
    bool passed = true;
    for (std::size_t i = 0; i < summary.size(); ++i) {
      const auto& result = summary[i];
      const bool meets =
          result.count > 0 && result.minimum >= minimum_required[i];
      passed = passed && meets;
      std::cout << names[i] << ": min=" << result.minimum
                << " avg=" << result.average() << " max=" << result.maximum
                << " fps, required=" << minimum_required[i] << " => "
                << (meets ? "PASS" : "FAIL") << '\n';
    }
    std::cout << "sample_rate=" << sample_rate
              << " block_frames=" << block_frames << " queue_rejected_blocks="
              << rejected_blocks.load(std::memory_order_relaxed) << '\n';
    return passed ? 0 : 1;
  } catch (const std::exception& error) {
    std::cerr << "E> " << error.what() << '\n';
    return 2;
  }
}
