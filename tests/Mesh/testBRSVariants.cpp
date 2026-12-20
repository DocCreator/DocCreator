/*
  readBRS() and writeBRS() in each variant of the BRS format (cf brs.cpp):
  with or without LZHAM, with or without index compression. This file is
  built once per variant, with brs.cpp and BRS_NO_LZHAM or
  BRS_NO_INDEXBUFFERCOMPRESSION (cf CMakeLists.txt); the library, and
  data/Mesh, use both.

  B: the variants without LZHAM did not compile, and checked nothing of
  what they read; the writer with LZHAM stored floats at misaligned
  addresses, and wrote unused vertices uninitialised.
*/

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "Mesh.hpp"
#include "brs.hpp"

namespace {

#if defined(BRS_NO_LZHAM) && defined(BRS_NO_INDEXBUFFERCOMPRESSION)
  const std::string VARIANT = "noLZHAMnoIndexCompression";
#elif defined(BRS_NO_LZHAM)
  const std::string VARIANT = "noLZHAM";
#elif defined(BRS_NO_INDEXBUFFERCOMPRESSION)
  const std::string VARIANT = "noIndexCompression";
#else
  const std::string VARIANT = "default";
#endif

  const int VERTICES = 1;
  const int TEXCOORDS = 2;
  const int NORMALS = 4;

  std::string
  tmpFilename(const std::string &name)
  {
    return "tmp_testBRS_" + VARIANT + "_" + name + ".brs";
  }

  std::vector<unsigned char>
  readBytes(const std::string &filename)
  {
    std::ifstream in(filename, std::ios::binary);
    return std::vector<unsigned char>(std::istreambuf_iterator<char>(in),
                                      std::istreambuf_iterator<char>());
  }

  void
  writeBytes(const std::string &filename, const std::vector<unsigned char> &bytes)
  {
    std::ofstream out(filename, std::ios::binary);
    out.write(reinterpret_cast<const char *>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
  }

  /*
    @return a grid of 4 x 3 cells with the data of @a type, and
    @a numUnused vertices that no triangle uses, at the end
  */
  Mesh
  makeGrid(int type, uint32_t numUnused = 0)
  {
    const uint32_t w = 4, h = 3;
    Mesh m;
    m.allocateVertices((w + 1) * (h + 1) + numUnused);
    if (type & TEXCOORDS)
      m.allocateTexCoords();
    if (type & NORMALS)
      m.allocateNormals();
    for (uint32_t i = 0; i < m.numVertices(); ++i) {
      m.vertices[3 * i + 0] = static_cast<float>(i % (w + 1));
      m.vertices[3 * i + 1] = static_cast<float>(i / (w + 1));
      m.vertices[3 * i + 2] = 0.25f * static_cast<float>(i);
      if (type & TEXCOORDS) {
        m.texCoords[2 * i + 0] = 0.1f * static_cast<float>(i);
        m.texCoords[2 * i + 1] = 0.05f * static_cast<float>(i);
      }
      if (type & NORMALS) {
        m.normals[3 * i + 0] = 0.f;
        m.normals[3 * i + 1] = 0.01f * static_cast<float>(i);
        m.normals[3 * i + 2] = 1.f;
      }
    }
    m.allocateTriangles(2 * w * h);
    uint32_t *t = m.triangles.data();
    for (uint32_t y = 0; y < h; ++y) {
      for (uint32_t x = 0; x < w; ++x) {
        const uint32_t i0 = y * (w + 1) + x, i1 = i0 + 1, i2 = i0 + w + 1, i3 = i2 + 1;
        for (const uint32_t i : { i0, i1, i3, i0, i3, i2 })
          *t++ = i;
      }
    }
    return m;
  }

  //@return the values of each vertex of @a m, sorted: vertices may be reordered
  std::vector<std::array<float, 8>>
  vertexValues(const Mesh &m)
  {
    std::vector<std::array<float, 8>> v(m.numVertices());
    for (uint32_t i = 0; i < m.numVertices(); ++i) {
      v[i] = { m.vertices[3 * i], m.vertices[3 * i + 1], m.vertices[3 * i + 2],
               0.f, 0.f, 0.f, 0.f, 0.f };
      if (m.hasTexCoords()) {
        v[i][3] = m.texCoords[2 * i];
        v[i][4] = m.texCoords[2 * i + 1];
      }
      if (m.hasNormals()) {
        v[i][5] = m.normals[3 * i];
        v[i][6] = m.normals[3 * i + 1];
        v[i][7] = m.normals[3 * i + 2];
      }
    }
    std::sort(v.begin(), v.end());
    return v;
  }

  //@return the positions of the corners of the triangles of @a m, sorted
  std::vector<std::array<float, 9>>
  trianglePositions(const Mesh &m)
  {
    std::vector<std::array<float, 9>> t(m.numTriangles());
    for (uint32_t i = 0; i < m.numTriangles(); ++i) {
      //the corners of a triangle may be rotated: start at the smallest
      std::array<std::array<float, 3>, 3> c;
      for (int k = 0; k < 3; ++k) {
        const uint32_t v = m.triangles[3 * i + k];
        c[k] = { m.vertices[3 * v], m.vertices[3 * v + 1], m.vertices[3 * v + 2] };
      }
      const int first = static_cast<int>(std::min_element(c.begin(), c.end()) - c.begin());
      for (int k = 0; k < 3; ++k)
        for (int j = 0; j < 3; ++j)
          t[i][3 * k + j] = c[(first + k) % 3][j];
    }
    std::sort(t.begin(), t.end());
    return t;
  }

  bool
  isEmpty(const Mesh &m)
  {
    return m.numVertices() == 0 && m.numTriangles() == 0 && !m.hasNormals()
           && !m.hasTexCoords();
  }

  //@return true if readBRS() refuses @a bytes, and leaves its mesh empty
  bool
  refused(const std::vector<unsigned char> &bytes)
  {
    const std::string filename = tmpFilename("refused");
    writeBytes(filename, bytes);
    Mesh m = makeGrid(VERTICES);
    const bool ok = readBRS(filename, m);
    std::remove(filename.c_str());
    return !ok && isEmpty(m);
  }

  const int TYPES[] = { VERTICES, VERTICES | TEXCOORDS, VERTICES | NORMALS,
                        VERTICES | TEXCOORDS | NORMALS };

} //namespace

TEST_CASE("readBRS reads back what writeBRS wrote, in this variant")
{
  INFO("variant " << VARIANT);
  for (const int type : TYPES) {
    INFO("type " << type);
    const Mesh a = makeGrid(type);
    const std::string filename = tmpFilename("roundtrip");
    REQUIRE(writeBRS(filename, a));
    Mesh b;
    REQUIRE(readBRS(filename, b));
    std::remove(filename.c_str());

    REQUIRE(b.numVertices() == a.numVertices());
    REQUIRE(b.numTriangles() == a.numTriangles());
    REQUIRE(b.hasTexCoords() == a.hasTexCoords());
    REQUIRE(b.hasNormals() == a.hasNormals());
    REQUIRE(vertexValues(a) == vertexValues(b));
    REQUIRE(trianglePositions(a) == trianglePositions(b));
  }
}

TEST_CASE("writeBRS writes the same bytes for the same mesh")
{
  //B: the values of unused vertices were what malloc() gave
  INFO("variant " << VARIANT);
  for (const int type : TYPES) {
    INFO("type " << type);
    const Mesh m = makeGrid(type, 3);
    const std::string f1 = tmpFilename("same1");
    const std::string f2 = tmpFilename("same2");
    REQUIRE(writeBRS(f1, m));
    REQUIRE(writeBRS(f2, m));
    const std::vector<unsigned char> b1 = readBytes(f1);
    REQUIRE(! b1.empty());
    REQUIRE(b1 == readBytes(f2));

    Mesh read;
    REQUIRE(readBRS(f1, read));
    REQUIRE(read.numVertices() == m.numVertices());
    REQUIRE(read.numTriangles() == m.numTriangles());
    std::remove(f1.c_str());
    std::remove(f2.c_str());
  }
}

TEST_CASE("readBRS refuses a damaged file of this variant")
{
  INFO("variant " << VARIANT);
  const std::string filename = tmpFilename("damaged");
  REQUIRE(writeBRS(filename, makeGrid(VERTICES | TEXCOORDS | NORMALS)));
  const std::vector<unsigned char> bytes = readBytes(filename);
  std::remove(filename.c_str());

  SECTION("truncated anywhere")
  {
    for (size_t n = 0; n < bytes.size(); ++n) {
      INFO("first " << n << " bytes of " << bytes.size());
      REQUIRE(refused(std::vector<unsigned char>(bytes.begin(), bytes.begin() + n)));
    }
  }

#ifdef BRS_NO_LZHAM
  SECTION("with bytes after its data")
  {
    //the data is the rest of the file: one more byte does not match it
    // (LZHAM reads its own sizes, and what follows its data is not read)
    std::vector<unsigned char> longer = bytes;
    longer.push_back(0);
    REQUIRE(refused(longer));
  }
#endif

  SECTION("counts that do not match the data")
  {
    //the vertex count, then the triangle count, after the header
    for (const size_t offset : { size_t(4), size_t(8) }) {
      for (const unsigned char delta : { 1, 0x80 }) {
        std::vector<unsigned char> d = bytes;
        d[offset] = static_cast<unsigned char>(d[offset] ^ delta);
        INFO("byte " << offset << " xor " << int(delta));
        REQUIRE(refused(d));
      }
    }
  }
}

TEST_CASE("readBRS refuses, or reads, the meshes of data/Mesh")
{
  //they are in the default variant: another one cannot read them
  INFO("variant " << VARIANT);
  const std::string plane = std::string(MESH_DATA_DIR) + "/PlaneRegular.brs";
  Mesh m;
  const bool ok = readBRS(plane, m);
  if (VARIANT == "default") {
    REQUIRE(ok);
    REQUIRE(m.isValid());
  }
  else {
    REQUIRE(! ok);
    REQUIRE(isEmpty(m));
  }
}
