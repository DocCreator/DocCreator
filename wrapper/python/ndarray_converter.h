# ifndef __NDARRAY_CONVERTER_H__
# define __NDARRAY_CONVERTER_H__

#include <Python.h>
#include <opencv2/core/core.hpp>


class NDArrayConverter {
public:
    // must call this first, or the other routines don't work!
    static bool init_numpy();
    
    static bool toMat(PyObject* o, cv::Mat &m);
    static PyObject* toNDArray(const cv::Mat& mat);
};

//
// Define the type converter
//

#include <pybind11/pybind11.h>

namespace pybind11 { namespace detail {
    
template <> struct type_caster<cv::Mat> {
public:
    
    PYBIND11_TYPE_CASTER(cv::Mat, const_name("numpy.ndarray"));
    
    /*
      B: toMat() says why it refuses an argument with a python error, which
      load() left pending while returning false: pybind11 then raised its
      own TypeError, "incompatible function arguments", which did not say
      that the array was of the wrong type, or which one. When conversions
      are allowed (the call is not looking for an overload that needs
      none), that error is raised instead.
    */
    bool load(handle src, bool convert) {
        if (NDArrayConverter::toMat(src.ptr(), value))
            return true;
        if (!convert || !PyErr_Occurred()) {
            PyErr_Clear();
            return false;
        }
        throw error_already_set();
    }
    
    static handle cast(const cv::Mat &m, return_value_policy, handle /*defval*/) {
        return handle(NDArrayConverter::toNDArray(m));
    }
};
    
    
}} // namespace pybind11::detail

# endif
