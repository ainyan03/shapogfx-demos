#ifndef WATCH_POOL_HPP
#define WATCH_POOL_HPP

#include <cstddef>
#include <cstdint>

namespace watch {

// Memory for the lifetime of the program: a block from platform::alloc(),
// taken once at start-up and cut into pieces here. Nothing is given back, so
// the demo never allocates while it runs.
class Pool {
 public:
  void init(void *memory, size_t bytes) {
    base_ = static_cast<uint8_t *>(memory);
    size_ = memory ? bytes : 0;
    used_ = 0;
    failed_ = memory == nullptr;
  }

  // nullptr (and failed() from then on) when it does not fit
  void *take(size_t bytes, size_t align = 8) {
    const size_t at = (used_ + align - 1) & ~(align - 1);
    if (at > size_ || bytes > size_ - at) {
      failed_ = true;
      return nullptr;
    }
    used_ = at + bytes;
    return base_ + at;
  }
  template <class T>
  T *take(size_t count) {
    if (count > SIZE_MAX / sizeof(T)) {
      failed_ = true;
      return nullptr;
    }
    return static_cast<T *>(take(count * sizeof(T), alignof(T)));
  }

  size_t used() const { return used_; }
  size_t size() const { return size_; }
  bool failed() const { return failed_; }

 private:
  uint8_t *base_ = nullptr;
  size_t size_ = 0, used_ = 0;
  bool failed_ = true;
};

}  // namespace watch

#endif
