# meson.build — EL5805 PDS Audio Laboratory
# v0.24.0
#
# Build targets:
#   pds_spec         — main executable (audio backend + Qt6 GUI)
#   test_pds         — unit test executable (GTest)
#   bm_dsp           — Google Benchmark harness (optional)
#
# Configure:
#   meson setup builddir
#
# Build:
#   cd builddir && ninja
#
# Test:
#   cd builddir && ninja test
#   cd builddir && ctest --output-on-failure

project('pds_spec', 'cpp',
  version         : '0.24.0',
  default_options : [
    'cpp_std=c++20',
    'warning_level=3',
    'werror=false',
    'buildtype=debugoptimized',
  ]
)

# ---------------------------------------------------------------------------
# Compiler flags
# ---------------------------------------------------------------------------

cxx = meson.get_compiler('cpp')

extra_flags = [
  '-Wno-unused-parameter',   # Many audio callback parameters are documented
                             # but unused in stub implementations.
]

add_project_arguments(extra_flags, language : 'cpp')

# ---------------------------------------------------------------------------
# External dependencies
# ---------------------------------------------------------------------------

qt6     = import('qt6')
qt6_dep = dependency('qt6', modules : ['Core', 'Widgets', 'Gui'])
boost   = dependency('boost', modules : ['program_options'])
sndfile = dependency('sndfile')
# DESIGN LORE: FFTW (single precision) is required, not optional: the
# statement asks for the transforms of the instruments to be computed
# with it, so a missing library must stop meson setup instead of failing
# later.  It goes into every target that compiles dsp_sources.
fftw    = dependency('fftw3f')
gtest   = dependency('gtest', main : true, required : false)
gbench  = dependency('benchmark',        required : false)
# The instrument thread (app/instrument_worker) and its tests use std::thread.
threads = dependency('threads')

# ---------------------------------------------------------------------------
# Audio backend dependencies — all optional, but at least one is required.
# Each found backend contributes its source file, dependency, and a
# compile-time feature flag consumed by main.cpp.
# ---------------------------------------------------------------------------

jack_dep      = dependency('jack',             required : false)
alsa_dep      = dependency('alsa',             required : false)
pipewire_dep  = dependency('libpipewire-0.3',  required : false)
if pipewire_dep.found()
  # PipeWire's headers use GNU statement-expression extensions
  # (see spa/utils/hook.h) that trip -Wpedantic under warning_level=3
  # when the include path isn't treated as a system path. Marking the
  # dependency as 'system' switches it to -isystem, silencing warnings
  # from headers we don't own without weakening -Wpedantic elsewhere.
  pipewire_dep = pipewire_dep.as_system('system')
endif

backend_sources = files('src/backends/backend_probe.cpp')
backend_deps    = []
backend_flags   = []

if jack_dep.found()
  backend_sources += files('src/backends/jack_backend.cpp')
  backend_deps    += jack_dep
  backend_flags   += '-DHAVE_JACK'
  message('Backend: JACK found')
else
  warning('Backend: JACK not found — --jack will not be available')
endif

if alsa_dep.found()
  backend_sources += files('src/backends/alsa_backend.cpp')
  backend_deps    += alsa_dep
  backend_flags   += '-DHAVE_ALSA'
  message('Backend: ALSA found')
else
  warning('Backend: ALSA not found — --alsa will not be available')
endif

if pipewire_dep.found()
  backend_sources += files('src/backends/pipewire_backend.cpp')
  backend_deps    += pipewire_dep
  backend_flags   += '-DHAVE_PIPEWIRE'
  message('Backend: PipeWire found')
else
  warning('Backend: PipeWire not found — --pipewire will not be available')
endif

if backend_sources.length() == 0
  error('No audio backend found.  Install at least one of: '
      + 'libjack-jackd2-dev, libasound2-dev, libpipewire-0.3-dev')
endif

add_project_arguments(backend_flags, language : 'cpp')

# Backend selection from the command line, used by pds_spec (and
# tested); it needs Boost.Program_options, so it is not in
# backend_sources, which bm_dsp also uses.
selection_sources = files('src/backends/backend_selection.cpp')

# ---------------------------------------------------------------------------
# Include directories
# ---------------------------------------------------------------------------

inc = include_directories('include')

# ---------------------------------------------------------------------------
# Qt MOC and UI code generation
# ---------------------------------------------------------------------------

qt_sources = qt6.preprocess(
  moc_headers : [
    'include/ui/mainwindow.h',
    'include/ui/scope_view.h',
    'include/ui/scope_controls.h',
    'include/ui/spectrum_view.h',
    'include/ui/spectrogram_view.h',
    'include/ui/spectrogram_controls.h',
    'include/ui/spectrum_magnitude_controls.h',
    'include/ui/spectrum_frequency_controls.h',
    'include/ui/spectrum_trigger_controls.h',
  ],
  ui_files : [
    'src/ui/mainwindow.ui',
  ],
  include_directories : inc
)

# ---------------------------------------------------------------------------
# Core infrastructure sources (instructor-owned, students do NOT modify)
# ---------------------------------------------------------------------------

# DSP and core sources — NO Qt headers.  Safe to link into test_pds and bm_dsp.
#
# audio_pipeline<T> and audio_source<T> are header-only templates;
# audio_engine.cpp is the only core .cpp because it provides explicit
# template instantiations.
# Every DSP template declares its interface in a header and defines it in
# the matching .cpp with explicit instantiations for float and q15_t; see
# the convention note in include/core/audio_processor.h.  The only
# header-only template left is prealloc_ringbuffer, which is generic over
# its element type and so has no finite instantiation set.
dsp_sources = files(
  'src/core/audio_engine.cpp',
  'src/core/audio_file_reader.cpp',
  'src/core/impulse_response_file.cpp',
  'src/core/spsc_sample_queue.cpp',
  'src/core/stream_resampler.cpp',
  'src/dsp/volume.cpp',
  'src/dsp/transition_mixer.cpp',
  'src/dsp/smoothed_volume.cpp',
  'src/dsp/smoothed_hum_filter.cpp',
  'src/dsp/smoothed_equalizer.cpp',
  'src/dsp/smoothed_delay.cpp',
  # Stages of Project 1 for the path of channel B.
  'src/dsp/biquad.cpp',
  'src/dsp/cascade.cpp',
  'src/dsp/filter_bank.cpp',
  'src/dsp/equalizer.cpp',
  'src/dsp/equalizer_design.cpp',
  'src/dsp/delay_line.cpp',
  'src/dsp/hum_filter.cpp',
  # FFTW wrappers of Homework 3, used by the instruments.
  'src/dsp/real_fft.cpp',
  # Frequency axis shared by the spectrum analyzer and the spectrogram.
  'src/dsp/frequency_grid.cpp',
  # Analysis window shared by the spectrum analyzer and the spectrogram.
  'src/dsp/analysis_window.cpp',
  # Spectrum estimator and its parts.
  'src/dsp/fft_size.cpp',
  'src/dsp/chirp_z.cpp',
  'src/dsp/evaluation_plan.cpp',
  'src/dsp/cell_peaks.cpp',
  'src/dsp/spectrum_estimator.cpp',
  'src/dsp/trigger_phase.cpp',
  'src/dsp/cross_spectrum_average.cpp',
  # Capture of channels A and B for the instrument thread.
  'src/acquisition/frame_queue.cpp', 
  'src/acquisition/capture_taps.cpp',     
  # Building blocks of the instruments (Project 2).
  'src/dsp/sample_history.cpp',
  'src/dsp/spectrogram_segmenter.cpp',
  'src/dsp/trigger_detector.cpp',
  'src/dsp/excursion_tracker.cpp',
  'src/dsp/moving_average.cpp',
  'src/dsp/adaptive_trigger.cpp',
  'src/dsp/bin_extrema.cpp',
  'src/dsp/windowed_sinc_interpolator.cpp',
  'src/dsp/crossing_refiner.cpp',
  'src/dsp/scale_sequence.cpp',
)

# The instruments — NO Qt headers either.  Add the sources of your
# oscilloscope and spectrum analyzer here: the application, the tests and
# the benchmarks are built with them.
#
# DESIGN LORE: They are kept apart from dsp_sources because they are the
# part of the code that the evaluation harness links against, through
# the functions of src/instruments/factory.cpp.
instrument_sources = files(
  'src/instruments/factory.cpp',
  'src/instruments/provisional_instruments.cpp',
  'src/instruments/mib_oscilloscope.cpp',
  'src/instruments/mib_spectrum_analyzer.cpp',
  'src/instruments/spectrum_analyzer_policy.cpp',
  'src/instruments/mib_spectrogram.cpp',  
  'src/instruments/scope_trace_builder.cpp',
  'src/instruments/scope_trigger.cpp',
  'src/instruments/scope_autoscaler.cpp',
  'src/instruments/spectrum_frame_gate.cpp',
  'src/instruments/response_estimator.cpp',
)

# Application glue — no Qt either: the processing path and the instrument
# thread, shared by pds_spec and test_pds.
app_sources = files(
  'src/app/capture_status_log.cpp',
  'src/app/integrated_route.cpp',
  'src/app/pausable_audio_source.cpp',
  'src/app/processing_route.cpp',
  'src/app/instrument_worker.cpp',
  'src/app/scope_link.cpp',
  'src/app/magnitude_scale.cpp',
  'src/app/frequency_navigation.cpp',
  'src/app/phase_display.cpp',
  'src/app/spectrogram_reducer.cpp',
)

# Data of the report graphs (#54, #55) — no Qt, instrument frames to CSV.
# report_sources is shared by every report tool; each instrument adds its
# <instrument>_figures.cpp to report_figure_sources (see doc/informe/README.md)
# and its own informe_graficas_<instrumento> executable below.
report_sources = files(
  'src/report/csv_writer.cpp',
)
spectrum_analyzer_figure_sources = files(
  'src/report/spectrum_analyzer_figures.cpp',
)
report_figure_sources = [
  spectrum_analyzer_figure_sources,
]

# UI sources — pull in Qt headers; must NOT be linked into test_pds or bm_dsp.
ui_sources = files(
  'src/ui/audio_controls_panel.cpp',
  'src/ui/mainwindow.cpp',
  'src/ui/instrument_placeholder.cpp',
  'src/ui/graticule.cpp',
  'src/ui/scope_view.cpp',
  'src/ui/scope_panel.cpp',
  'src/ui/scale_selector.cpp',
  'src/ui/scope_controls.cpp',
  'src/ui/trigger_condition_form.cpp',
  'src/ui/spectrum_view.cpp',
  'src/ui/spectrum_magnitude_controls.cpp',
  'src/ui/spectrum_frequency_controls.cpp',
  'src/ui/spectrum_panel.cpp',
  'src/ui/spectrum_phase_view.cpp',
  'src/ui/spectrum_trigger_controls.cpp',
  'src/ui/spectrogram_view.cpp',
  'src/ui/spectrogram_controls.cpp',
  'src/ui/spectrogram_panel.cpp',
  'src/ui/spectrogram_color_map.cpp',
  'src/ui/spectrogram_scale_bar.cpp',
)

# ---------------------------------------------------------------------------
# Main executable
# ---------------------------------------------------------------------------

executable('pds_spec',
  sources : [
    dsp_sources,
    instrument_sources,
    app_sources,
    ui_sources,
    backend_sources,
    selection_sources,
    qt_sources,
    'src/main.cpp',
  ],
  include_directories : inc,
  dependencies        : [qt6_dep, boost, sndfile, fftw, threads]
                        + backend_deps,
)

# Modification: agrega la herramienta de medición de cuadros recibidos.
# Generado por: Codex (OpenAI)
# Guiado por: Mariano Mora
# Razón guía: cuantificar NFR-3 sin alterar los instrumentos ni abrir audio.
executable('m5_05_refresh_rate_probe',
  sources : [
    dsp_sources,
    instrument_sources,
    app_sources,
    'tools/m5_05_refresh_rate_probe.cpp',
  ],
  include_directories : inc,
  dependencies        : [qt6_dep, sndfile, fftw, threads],
)

# Modification: agrega la herramienta que genera los datos de las gráficas
# 1 a 3 del informe con cuadros del analizador (#54, #55).
# Generado por: Claude Opus 5.5 (Anthropic)
# Guiado por: Isaac Vanderlucht
# Razón guía: las gráficas deben construirse con cuadros de los instrumentos
# del grupo (sección 4.1 del enunciado) y poder regenerarse.
executable('informe_graficas_analizador',
  sources : [
    dsp_sources,
    instrument_sources,
    report_sources,
    spectrum_analyzer_figure_sources,
    'tools/informe_graficas_analizador.cpp',
  ],
  include_directories : inc,
  dependencies        : [sndfile, fftw, threads],
)

# Gráfica del espectrograma de ambos canales tras el ecualizador.
# Generado por: Codex (OpenAI)
# Guiado por: Mariano Mora
# Razón guía: representar cuadros reales del instrumento con Tw y traslape.
executable('informe_graficas_espectrograma',
  sources : [
    dsp_sources,
    instrument_sources,
    report_sources,
    'tools/informe_graficas_espectrograma.cpp',
  ],
  include_directories : inc,
  dependencies        : [sndfile, fftw, threads],
)

# Mide NFR-17 a NFR-21 con cuadros reales y la reducción de pantalla.
# Generado por: Codex (OpenAI)
# Guiado por: Mariano Mora
# Razón guía: reportar el cumplimiento cuantitativo del espectrograma.
executable('informe_nfr_espectrograma',
  sources : [
    dsp_sources,
    instrument_sources,
    report_sources,
    app_sources,
    'tools/informe_nfr_espectrograma.cpp',
  ],
  include_directories : inc,
  dependencies : [sndfile, fftw, threads],
)

# ---------------------------------------------------------------------------
# Unit tests
# ---------------------------------------------------------------------------

if gtest.found()
  spectrogram_controls_moc = qt6.preprocess(
    moc_headers : ['include/ui/spectrogram_controls.h'],
    include_directories : inc,
  )
  spectrogram_controls_test_exe = executable('test_spectrogram_controls',
    sources : [
      'tests/test_spectrogram_controls.cpp',
      'src/ui/spectrogram_controls.cpp',
      spectrogram_controls_moc,
    ],
    include_directories : inc,
    dependencies : [gtest, qt6_dep],
  )
  test('spectrogram controls', spectrogram_controls_test_exe,
    env : ['QT_QPA_PLATFORM=offscreen'],
    timeout : 30,
  )

  audio_controls_test_exe = executable('test_audio_controls_panel',
    sources : [
      'tests/test_audio_controls_panel.cpp',
      'src/ui/audio_controls_panel.cpp',
      'src/app/pausable_audio_source.cpp',
      dsp_sources,
    ],
    include_directories : inc,
    dependencies : [gtest, qt6_dep, sndfile, fftw, threads] + backend_deps,
  )
  test('audio controls panel', audio_controls_test_exe,
    env : ['QT_QPA_PLATFORM=offscreen'],
    timeout : 30,
  )

  test_sources = files(
    'tests/test_infrastructure.cpp',
    'tests/test_instruments.cpp',
    'tests/test_fixed_point.cpp',
    'tests/test_impulse_response_file.cpp',
    'tests/test_spsc_sample_queue.cpp',
    'tests/test_audio_source.cpp',
    'tests/test_stream_resampler.cpp',
    'tests/test_audio_file_reader.cpp',
    'tests/test_alsa_transfer.cpp',
    'tests/test_backend_selection.cpp',
    'tests/test_audio_backend.cpp',
    # Project 1 stages
    'tests/test_biquad.cpp',
    'tests/test_biquad_reference.cpp',
    'tests/test_biquad_q15.cpp',
    'tests/test_cascade_q15.cpp',
    'tests/test_filter_bank.cpp',
    'tests/test_equalizer.cpp',
    'tests/test_equalizer_design.cpp',
    'tests/test_delay_line.cpp',
    'tests/test_hum_filter.cpp',
    # Homework 3 FFTW wrappers
    'tests/test_fftw_wrappers.cpp',
    'tests/test_real_fft.cpp',
    # Project 2
    'tests/test_factory.cpp',   
    'tests/test_frame_queue.cpp',
    'tests/test_capture_status_log.cpp',
    'tests/test_capture_taps.cpp',             
    'tests/test_instrument_worker.cpp',
    'tests/test_processing_route.cpp',
    'tests/test_integrated_route.cpp',
    'tests/test_pausable_audio_source.cpp',
    'tests/test_transition_mixer.cpp',
    'tests/test_crossfaded_stage.cpp',
    'tests/test_smoothed_volume.cpp',
    'tests/test_smoothed_hum_filter.cpp',
    'tests/test_smoothed_equalizer.cpp',
    'tests/test_smoothed_delay.cpp',
    'tests/test_frequency_grid.cpp',
    'tests/test_analysis_window.cpp',
    'tests/test_fft_size.cpp',
    'tests/test_chirp_z.cpp',
    'tests/test_evaluation_plan.cpp',
    'tests/test_cell_peaks.cpp',
    'tests/test_spectrum_estimator.cpp',
    'tests/test_trigger_phase.cpp',
    'tests/test_cross_spectrum_average.cpp',
    'tests/test_spectrum_analyzer_policy.cpp',
    'tests/test_spectrum_frames.cpp',
    'tests/test_spectrum_analyzer.cpp',
    'tests/test_spectrum_frame_gate.cpp',
    'tests/test_spectrum_trigger_analysis.cpp',
    'tests/test_spectrum_phase.cpp',
    'tests/test_response_estimator.cpp',
    'tests/test_spectrum_response.cpp',
    'tests/test_instrument_link.cpp',
    'tests/test_magnitude_scale.cpp',
    'tests/test_frequency_navigation.cpp',
    'tests/test_phase_display.cpp',
    'tests/test_sample_history.cpp',
    'tests/test_spectrogram_segmenter.cpp',
    'tests/test_spectrogram_columns.cpp',
    'tests/test_spectrogram_reducer.cpp',
    'tests/test_spectrogram.cpp',
    'tests/test_spectrogram_color_map.cpp',
    'tests/test_spectrum_analyzer_figures.cpp',
    'tests/test_csv_writer.cpp',
    'src/ui/spectrogram_color_map.cpp',
    'tests/test_oscilloscope.cpp',
    'tests/test_trigger_detector.cpp',
    'tests/test_excursion_tracker.cpp',
    'tests/test_moving_average.cpp',
    'tests/test_adaptive_trigger.cpp',
    'tests/test_bin_extrema.cpp',
    'tests/test_windowed_sinc_interpolator.cpp',
    'tests/test_scope_trace_builder.cpp',
    'tests/test_scope_trigger.cpp',
    'tests/test_crossing_refiner.cpp',
    'tests/test_scale_sequence.cpp',
    'tests/test_scope_autoscaler.cpp',
    'tests/test_triple_buffer.cpp',
    'tests/test_scope_link.cpp',
  )
  # Needs the JACK library to build, and a running server to run (it
  # skips itself without one).
  if jack_dep.found()
    test_sources += files('tests/test_jack_backend.cpp')
  endif

  test_exe = executable('test_pds',
    sources : [
      dsp_sources,
      instrument_sources,
      app_sources,
      report_sources,
      report_figure_sources,
      backend_sources,
      selection_sources,
      test_sources,
    ],
    include_directories : inc,
    dependencies        : [gtest, boost, sndfile, fftw, threads] + backend_deps,
  )

  # Modificación: tiempo límite de la suite con margen para los sanitizers.
  # Generado por: Claude Opus 5.5 (Anthropic)
  # Guiado por: José Barquero
  # Razón guía: con -Dbuildtype=debug, ASan y UBSan la suite tarda unos
  #   9 min (las pruebas de aceptación recorren muchas Fs, vistas y
  #   señales); con debugoptimized, unos 2 min. Con 300 s meson la cortaba
  #   (TIMEOUT) aunque todas las pruebas pasaran.
  test('unit tests', test_exe,
    timeout     : 1200,
    is_parallel : true,
  )
else
  warning('GTest not found — unit tests will not be built.')
endif

# ---------------------------------------------------------------------------
# Benchmarks (optional)
# ---------------------------------------------------------------------------

if gbench.found()
  executable('bm_dsp',
    sources : [
      dsp_sources,
      instrument_sources,
      backend_sources,
      'benchmarks/bm_dsp.cpp',
    ],
    include_directories : inc,
    dependencies        : [gbench, sndfile, fftw] + backend_deps,
  )
endif

# ---------------------------------------------------------------------------
# Documentation (optional — requires doxygen and dot/graphviz)
# ---------------------------------------------------------------------------

doxygen = find_program('doxygen', required : false)

if doxygen.found()
  # Resolve absolute paths that Doxyfile.in needs.
  src_dir  = meson.project_source_root()
  build_dir = meson.project_build_root()
  doc_dir  = join_paths(build_dir, 'docs')

  # Generate Doxyfile from the template in doc/Doxyfile.in.
  doxyfile = configure_file(
    input         : 'doc/Doxyfile.in',
    output        : 'Doxyfile',
    configuration : {
      'PROJECT_NAME'    : meson.project_name(),
      'PROJECT_VERSION' : meson.project_version(),
      'INPUT_DIR'       : join_paths(src_dir, 'include') + ' ' +
                          join_paths(src_dir, 'src'),
      'OUTPUT_DIR'      : doc_dir,
      'STRIP_FROM_PATH' : src_dir,
    }
  )

  # Custom target: ninja docs
  run_target('docs',
    command : [doxygen, doxyfile],
    depends : [],
  )

  message('Documentation: run "ninja docs" in the build directory.')
else
  message('Documentation: doxygen not found — install it to enable '
          + '"ninja docs".')
endif
