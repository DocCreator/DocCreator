#ifndef PARALLELFOR_HPP
#define PARALLELFOR_HPP

/*
  cv::parallel_for_(), with its hand-offs told to ThreadSanitizer. Not
  installed: only the sources of the library use it.

  B: OpenCV is not built with the sanitiser, so its thread pool hands the
  pieces of a loop to its workers, and takes them back, through
  synchronisation ThreadSanitizer cannot see. Every body was then reported
  as racing with the thread that called parallel_for_() (2475 reports in
  the tests), and cmake/sanitizers/tsan.supp suppressed any race with
  cv::parallel_for_ or cv::ParallelLoopBody in its stack: a real race
  between two pieces of a loop, or with another thread, was hidden as
  well. The hand-offs are now declared, and nothing is suppressed.
*/

#include <opencv2/core/core.hpp>

#if defined(__SANITIZE_THREAD__)
#define DC_PARALLELFOR_TSAN 1
#elif defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define DC_PARALLELFOR_TSAN 1
#endif
#endif

#ifdef DC_PARALLELFOR_TSAN
#include <sanitizer/tsan_interface.h>
#endif

namespace dc {

  /*
    Calls @a body(r) on pieces r of @a range, in parallel, as
    cv::parallel_for_(range, body, nstripes) does.

    With ThreadSanitizer, what the calling thread did before is seen by each
    piece, and what each piece did is seen by the calling thread after; two
    pieces are not ordered with each other.
  */
  template <typename Body>
  void
  parallelFor(const cv::Range &range, const Body &body, double nstripes = -1.)
  {
#ifdef DC_PARALLELFOR_TSAN
    /*
      The synchronisation addresses are derived from "this", not read from a
      member: reading a member before the acquire would be reported. And
      the body is a cv::ParallelLoopBody of its own, not a lambda given to
      cv::parallel_for_(): its wrapper, inline, reads the lambda before the
      body runs. Two addresses, so that a piece does not acquire what an
      earlier piece released.
    */
    class Annotated : public cv::ParallelLoopBody
    {
    public:
      explicit Annotated(const Body &b) : _body(b) {}
      const void *start() const { return this; }
      const void *end() const { return reinterpret_cast<const char *>(this) + 1; }
      void operator()(const cv::Range &r) const override
      {
        __tsan_acquire(const_cast<void *>(start()));
        _body(r);
        __tsan_release(const_cast<void *>(end()));
      }
    private:
      const Body &_body;
    };

    const Annotated annotated(body);
    __tsan_release(const_cast<void *>(annotated.start()));
    cv::parallel_for_(range, annotated, nstripes);
    __tsan_acquire(const_cast<void *>(annotated.end()));
#else
    cv::parallel_for_(range, body, nstripes);
#endif
  }

} //namespace dc

#endif /* ! PARALLELFOR_HPP */
