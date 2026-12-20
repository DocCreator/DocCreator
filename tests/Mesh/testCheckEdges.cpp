/*
  check_EdgesH(), which refuses a mesh whose triangles are not consistently
  oriented, or with an edge shared by more than two triangles, before the
  3D distortion.

  B: each wrongly oriented edge made it scan all the triangles, and print
  those around the edge: a mesh whose winding was flipped over a large part
  took a time quadratic in its number of triangles, and flooded stderr.
*/

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>

#include "Mesh.hpp"

namespace {

  //redirects std::cerr to a string while it exists
  class CerrCapture
  {
  public:
    CerrCapture()
      : _old(std::cerr.rdbuf(_stream.rdbuf()))
    {}
    ~CerrCapture() { std::cerr.rdbuf(_old); }
    CerrCapture(const CerrCapture &) = delete;
    CerrCapture &operator=(const CerrCapture &) = delete;

    std::string str() const { return _stream.str(); }
    size_t numLines() const
    {
      const std::string s = _stream.str();
      return static_cast<size_t>(std::count(s.begin(), s.end(), '\n'));
    }

  private:
    std::ostringstream _stream;
    std::streambuf *_old;
  };

  /*
    @return a grid of @a w x @a h cells, two triangles per cell, all with
    the same orientation, except those of the odd rows of cells when
    @a flipOddRows is true.
  */
  Mesh
  makeGrid(uint32_t w, uint32_t h, bool flipOddRows = false)
  {
    Mesh m;
    m.allocateVertices((w + 1) * (h + 1));
    for (uint32_t y = 0; y <= h; ++y) {
      for (uint32_t x = 0; x <= w; ++x) {
        float *v = &m.vertices[3 * (y * (w + 1) + x)];
        v[0] = static_cast<float>(x);
        v[1] = static_cast<float>(y);
        v[2] = 0.f;
      }
    }
    m.allocateTriangles(2 * w * h);
    uint32_t *t = m.triangles.data();
    for (uint32_t y = 0; y < h; ++y) {
      for (uint32_t x = 0; x < w; ++x) {
        const uint32_t i0 = y * (w + 1) + x;
        const uint32_t i1 = i0 + 1;
        const uint32_t i2 = i0 + (w + 1);
        const uint32_t i3 = i2 + 1;
        uint32_t tris[6] = { i0, i1, i3, i0, i3, i2 };
        if (flipOddRows && (y % 2) == 1) {
          std::swap(tris[1], tris[2]);
          std::swap(tris[4], tris[5]);
        }
        t = std::copy(tris, tris + 6, t);
      }
    }
    return m;
  }

} //namespace

TEST_CASE("check_EdgesH accepts consistently oriented meshes")
{
  //made before the capture: makeSphereMesh() writes a trace in a debug
  // build
  const Mesh grid = makeGrid(4, 3);
  const Mesh sphere = makeSphereMesh(1.f, 12, 24, true);
  CerrCapture cerr;
  REQUIRE(check_EdgesH(grid));
  REQUIRE(check_EdgesH(sphere));
  REQUIRE(cerr.str().empty());
}

TEST_CASE("check_EdgesH refuses a flipped triangle")
{
  Mesh m = makeGrid(4, 3);
  std::swap(m.triangles[3 * 7 + 1], m.triangles[3 * 7 + 2]);
  CerrCapture cerr;
  REQUIRE(! check_EdgesH(m));
  REQUIRE(cerr.str().find("orientation") != std::string::npos);
}

TEST_CASE("check_EdgesH refuses an edge shared by three triangles")
{
  Mesh grid = makeGrid(2, 1);
  //a third triangle on the diagonal (0, 4) of the first cell, with a new
  //vertex, oriented like the first triangle on it
  Mesh m;
  m.allocateVertices(grid.numVertices() + 1);
  std::copy(grid.vertices.begin(), grid.vertices.end(), m.vertices.begin());
  m.vertices[3 * grid.numVertices() + 2] = 1.f;
  m.allocateTriangles(grid.numTriangles() + 1);
  std::copy(grid.triangles.begin(), grid.triangles.end(), m.triangles.begin());
  const uint32_t extra[3] = { 4, 0, grid.numVertices() };
  std::copy(extra, extra + 3, m.triangles.begin() + 3 * grid.numTriangles());

  CerrCapture cerr;
  REQUIRE(! check_EdgesH(m));
  REQUIRE(cerr.str().find("more than 2 triangles") != std::string::npos);
}

TEST_CASE("check_EdgesH is linear, and says little, on a large flipped mesh")
{
  //500,000 triangles, and an edge wrongly oriented between every two rows
  //of cells: 499 x 500 = 249,500 of them. The quadratic version took 16 s
  //for 300 x 300 cells, in a release build, and its time grows with the
  //square: much more than the TIMEOUT of this test.
  const Mesh m = makeGrid(500, 500, true);
  CerrCapture cerr;
  REQUIRE(! check_EdgesH(m));
  INFO(cerr.str().substr(0, 2000));
  REQUIRE(cerr.numLines() <= 30);
  REQUIRE(cerr.str().find("249500 edges") != std::string::npos);
}
