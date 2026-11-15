/* Diseño de envoltorios RAII para FFTW3 en simple precisión (Issue 2).
 * 
 * Generado por: Agentic AI OpenCode
 * Guiado por: Mariano Mora
 * Razón guía: Implementación de clase envoltorio RAII para asignación y liberación segura de memoria alineada con fftwf_malloc y fftwf_free.
 *
 * Modificación: traslado al Proyecto 2 y formato con clang-format.
 * Generado por: Claude Opus 5.5 (Anthropic)
 * Guiado por: José Barquero
 * Razón guía: Reutilizar los envoltorios RAII de FFTW de la Tarea 3 en los
 * instrumentos; se descartan fftwf_plan.cpp (copia del header),
 * fftwf_allocator.cpp (vacío) y fftw_threading_guard (sin efecto).
 */

#ifndef FFTWF_ALLOCATOR_H
#define FFTWF_ALLOCATOR_H

#include <cstddef>
#include <cstdlib>
#include <memory>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>

extern "C" {
#include <fftw3.h>
}

namespace dsp {

/**
 * @brief RAII wrapper for FFTW single-precision aligned memory.
 *
 * Manages allocation/deallocation using fftwf_malloc and fftwf_free.
 * Non-copyable, moveable only.
 */
template <typename T>
class fftwf_aligned_buffer {
 public:
  using value_type = T;
  using size_type = std::size_t;
  using pointer = T*;
  using const_pointer = const T*;
  using reference = T&;
  using const_reference = const T&;

  fftwf_aligned_buffer() noexcept = default;

  explicit fftwf_aligned_buffer(size_type count) : size_(count) {
    if (count == 0) {
      data_ = nullptr;
      return;
    }
    data_ = static_cast<pointer>(fftwf_malloc(count * sizeof(T)));
    if (data_ == nullptr) {
      throw std::bad_alloc();
    }
  }

  ~fftwf_aligned_buffer() {
    if (data_ != nullptr) {
      fftwf_free(data_);
      data_ = nullptr;
    }
  }

  fftwf_aligned_buffer(const fftwf_aligned_buffer&) = delete;
  fftwf_aligned_buffer& operator=(const fftwf_aligned_buffer&) = delete;

  fftwf_aligned_buffer(fftwf_aligned_buffer&& other) noexcept
      : data_(other.data_), size_(other.size_) {
    other.data_ = nullptr;
    other.size_ = 0;
  }

  fftwf_aligned_buffer& operator=(fftwf_aligned_buffer&& other) noexcept {
    if (this != &other) {
      if (data_ != nullptr) {
        fftwf_free(data_);
      }
      data_ = other.data_;
      size_ = other.size_;
      other.data_ = nullptr;
      other.size_ = 0;
    }
    return *this;
  }

  [[nodiscard]] pointer data() noexcept {
    return data_;
  }
  [[nodiscard]] const_pointer data() const noexcept {
    return data_;
  }

  [[nodiscard]] size_type size() const noexcept {
    return size_;
  }

  [[nodiscard]] bool empty() const noexcept {
    return size_ == 0 || data_ == nullptr;
  }

  reference operator[](size_type index) noexcept {
    return data_[index];
  }
  const_reference operator[](size_type index) const noexcept {
    return data_[index];
  }

  void swap(fftwf_aligned_buffer& other) noexcept {
    std::swap(data_, other.data_);
    std::swap(size_, other.size_);
  }

 private:
  pointer data_ = nullptr;
  size_type size_ = 0;
};

using fftwf_buffer = fftwf_aligned_buffer<float>;

}  // namespace dsp

#endif  // FFTWF_ALLOCATOR_H
