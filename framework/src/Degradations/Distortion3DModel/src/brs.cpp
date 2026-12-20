#include "brs.hpp"

#include <algorithm>
#include <cassert>
#include <cmath> //isfinite
#include <cstring> //memcpy
#include <fstream>
#include <new> //bad_alloc
#include <iostream> //DEBUG
#include <limits>
#include <vector>

#include "Mesh.hpp"

/*
  The variant of the format: the indices compressed with
  IndexBufferCompression (USE_INDEXBUFFERCOMPRESSION), and all the data
  compressed with LZHAM (USE_LZHAM). A file written by one variant is not
  read by another. Both are on: the meshes of data/Mesh use them. Defining
  BRS_NO_INDEXBUFFERCOMPRESSION or BRS_NO_LZHAM turns one off (the tests
  build the other variants, cf tests/Mesh/CMakeLists.txt).
*/
#ifndef BRS_NO_INDEXBUFFERCOMPRESSION
#define USE_INDEXBUFFERCOMPRESSION 1
#endif

#ifndef BRS_NO_LZHAM
#define USE_LZHAM
#endif

#ifdef USE_INDEXBUFFERCOMPRESSION
#include "IndexBufferCompression/indexbuffercompression.h"
#include "IndexBufferCompression/indexbufferdecompression.h"
#endif //USE_INDEXBUFFERCOMPRESSION

#ifdef USE_LZHAM

// Define LZHAM_DEFINE_ZLIB_API causes lzham.h to remap the standard zlib.h
// functions/macro definitions to lzham's.
#define LZHAM_DEFINE_ZLIB_API
#include "lzham_static_lib.h"

#ifdef LZHAM_64BIT
#define LZHAMTEST_MAX_POSSIBLE_DICT_SIZE LZHAM_MAX_DICT_SIZE_LOG2_X64
// 256MB default dictionary size under x64 (max is 512MB, but this requires more
// than 4GB of physical memory without thrashing)
#define LZHAMTEST_DEFAULT_DICT_SIZE 28
#else
#define LZHAMTEST_MAX_POSSIBLE_DICT_SIZE LZHAM_MAX_DICT_SIZE_LOG2_X86
// 64MB default dictionary size under x86
#define LZHAMTEST_DEFAULT_DICT_SIZE LZHAM_MAX_DICT_SIZE_LOG2_X86
#endif

//"Huffman table update frequency. 0=Internal def, Def=8, higher=faster.
// Lower settings=slower decompression, but higher ratio. Note 1=impractically
// slow."
#define MY_LZHAM_TABLE_UPDATE_RATE 4 //LZHAM_DEFAULT_TABLE_UPDATE_RATE

//LZHAM can write buffer of size at most LZHAM_maxSize
static const size_t LZHAM_maxSize = UINT32_MAX;

#endif //USE_LZHAM

enum BRSType { VERTICES = 1, TEXCOORDS = 2, NORMALS = 4 };

const int HEADER = ('B' << 24 | 'R' << 16 | 'S' << 8);
const int HEADER_MASK = 0xFFFFFF00;
const int TYPE_MASK = 0x000000FF;

bool
readHeader(std::ifstream &in, BRSType &type)
{
  uint32_t t;
  in.read((char *)&t, sizeof(t));
  if (!in) { //B: in.bad() is not set by a short read
    return false;
  }

  if ((t & HEADER_MASK) != HEADER) {
    return false;
  }

  //B: checked as an integer before the cast: casting a value that is not
  // one of BRSType's to it is undefined
  const uint32_t typeValue = (t & TYPE_MASK);
  if (typeValue != VERTICES
      && typeValue != (VERTICES | TEXCOORDS)
      && typeValue != (VERTICES | NORMALS)
      && typeValue != (VERTICES | TEXCOORDS | NORMALS)) {
    return false;
  }
  type = static_cast<BRSType>(typeValue);

  return true;
}

bool
isBRSFile(const std::string &filename)
{
  std::ifstream in(filename.c_str(), std::ios::in | std::ios::binary);
  if (!in) {
    std::cerr<<"ERROR: unable to open: "<<filename<<"\n";
    return false;
  }
  BRSType type;
  return readHeader(in, type);
}

/*
  @return the number of bytes left to read in @a in, or 0 if it cannot
  tell. A size read from a file cannot be larger than that.
*/
static uint64_t
bytesLeft(std::istream &in)
{
  const std::streampos current = in.tellg();
  if (!in || current < 0)
    return 0;
  in.seekg(0, std::ios::end);
  const std::streampos end = in.tellg();
  in.seekg(current);
  if (!in || end < current)
    return 0;
  return static_cast<uint64_t>(end - current);
}

#ifdef USE_LZHAM

/*
  Write buffer @a data of size @a szb to ouput stream @a out compressed with LZHAM.
  It takes into account max size of buffer that LZHAM can handle and write in chunks if necessary.

  @param[in] szb  size in Bytes to write

 */
bool
writeLZHAM(std::ostream &out, const char *data, size_t szb)
{
  //from lzham.h
  // IMPORTANT: The values of m_dict_size_log2, m_table_update_rate,
  //  m_table_max_update_interval, and m_table_update_interval_slow_rate MUST
  // match during compression and decompression. The codec does not verify these
  // values for you,
  // if you don't use the same settings during decompression it will fail
  // (usually with a LZHAM_DECOMP_STATUS_FAILED_BAD_CODE error).

  //table_update_rate : Huffman table update frequency. 0=Internal def, Def=8, higher=faster.
  //        Lower settings=slower decompression, but higher ratio. Note
  //        1=impractically slow.

  lzham_compress_params params;
  memset(&params, 0, sizeof(params));
  params.m_struct_size = sizeof(lzham_compress_params);
  params.m_dict_size_log2 = LZHAMTEST_DEFAULT_DICT_SIZE;
  params.m_max_helper_threads = -1; // -1 try to autodetect
  params.m_level =
    LZHAM_COMP_LEVEL_UBER; //LZHAM_COMP_LEVEL_FASTER; //LZHAM_COMP_LEVEL_DEFAULT; //
  params.m_compress_flags |= LZHAM_COMP_FLAG_EXTREME_PARSING;
  params.m_compress_flags |= LZHAM_COMP_FLAG_DETERMINISTIC_PARSING;
  params.m_table_update_rate = MY_LZHAM_TABLE_UPDATE_RATE;

  const lzham_uint32 dict_size_log2 = params.m_dict_size_log2;
  const lzham_uint32 table_update_rate = params.m_table_update_rate;

  //B:REM: we save dict_size_log2 & table_update_rate at each call
  // If this function is called several times, it may takes disk space...
  out.write((const char *)&(dict_size_log2), sizeof(dict_size_log2));
  out.write((const char *)&(table_update_rate), sizeof(table_update_rate));

  //WARNING: lzham_compress_memory() can write at most a buffer of size UINT32_MAX !

  size_t toWriteSize = szb;
  size_t shift = 0;
  void *dst = nullptr;
  size_t dstSize = 0;

  while (toWriteSize > 0) {

    lzham_uint32 szw =
      (toWriteSize < LZHAM_maxSize) ? toWriteSize : LZHAM_maxSize;

    const size_t worstCaseSize = lzham_z_compressBound(szw);

    if (dstSize < worstCaseSize) {
      free(dst);
      dstSize = worstCaseSize;
      dst = malloc(dstSize);
      if (dst == nullptr)
	return false;
    }

    size_t out_num_bytes = worstCaseSize;
    lzham_compress_status_t status =
      lzham_compress_memory(&params,
                            static_cast<lzham_uint8 *>(dst),
                            &out_num_bytes,
                            (const lzham_uint8 *)(data + shift),
                            szw,
                            nullptr);
    if (status != LZHAM_COMP_STATUS_SUCCESS || out_num_bytes == 0u) {
      std::cerr << "Error: unable to compress buffer in LZHAM format\n";
      std::cerr << "status=" << status << " =?= LZHAM_COMP_STATUS_SUCCESS="
                << LZHAM_COMP_STATUS_SUCCESS << "\n";
      std::cerr << "LZHAM_COMP_STATUS_NOT_FINISHED="
                << LZHAM_COMP_STATUS_NOT_FINISHED << "\n";
      std::cerr << "LZHAM_COMP_STATUS_NEEDS_MORE_INPUT="
                << LZHAM_COMP_STATUS_NEEDS_MORE_INPUT << "\n";
      std::cerr << "LZHAM_COMP_STATUS_FAILED=" << LZHAM_COMP_STATUS_FAILED
                << "\n";
      std::cerr << "LZHAM_COMP_STATUS_FAILED_INITIALIZING="
                << LZHAM_COMP_STATUS_FAILED_INITIALIZING << "\n";
      std::cerr << "LZHAM_COMP_STATUS_INVALID_PARAMETER="
                << LZHAM_COMP_STATUS_INVALID_PARAMETER << "\n";
      std::cerr << "sizeToCompress=" << szw
                << " worstCaseSize=" << worstCaseSize
                << " out_num_bytes=" << out_num_bytes << "\n";
      free(dst);
      return false;
    }

    out.write((const char *)&out_num_bytes, sizeof(out_num_bytes));

    //std::cerr<<"writeC "<<out_num_bytes<<"\n";

    out.write((const char *)dst, out_num_bytes);

    assert(szw <= toWriteSize);
    toWriteSize -= szw;
    shift += szw;
  }

  free(dst);

  return true;
}


/*
  Read buffer @a data of size @a szb from input stream @a in compressed with LZHAM.

  @param[in] szb  size in Bytes to read

 */
bool
readLZHAM(std::istream &in, char *data, size_t szb)
{

  //B: the reads are checked with !in: in.bad() is not set by a short
  // read, which left the values read uninitialised
  lzham_uint32 dict_size_log2 = 0;
  in.read((char *)&dict_size_log2, sizeof(dict_size_log2));
  if (!in)
    return false;

  lzham_uint32 table_update_rate = 0;
  in.read((char *)&table_update_rate, sizeof(table_update_rate));
  if (!in)
    return false;

  lzham_decompress_params params;
  memset(&params, 0, sizeof(params));
  params.m_struct_size = sizeof(lzham_decompress_params);
  params.m_dict_size_log2 = dict_size_log2;
  params.m_table_update_rate = table_update_rate; //MY_LZHAM_TABLE_UPDATE_RATE

  //std::cerr<<"read dict_size_log2="<<dict_size_log2<<" table_update_rate="<<table_update_rate<<"\n";

  size_t toReadSize = szb;
  size_t shift = 0;
  void *src = nullptr;
  size_t srcSize = 0;

  while (toReadSize > 0) {

    lzham_uint32 szw =
      (toReadSize < LZHAM_maxSize) ? toReadSize : LZHAM_maxSize;

    if (shift + szw > szb) {
      std::cerr << "LZHAM: decompression failed (not enough space in buffer)\n";
      free(src);
      return false;
    }

    size_t comp_size = 0;
    in.read((char *)&comp_size, sizeof(comp_size));
    //std::cerr<<"readC "<<comp_size<<"\n";
    //B: and checked against the file before it is allocated
    if (!in || comp_size == 0 || comp_size > bytesLeft(in)) {
      free(src);
      return false;
    }

    if (srcSize < comp_size) {
      free(src);
      src = nullptr;
      srcSize = comp_size;
      src = malloc(srcSize);
      if (src == nullptr)
	return false;
    }

    in.read((char *)src, comp_size);
    if (!in) {
      std::cerr << "LZHAM: failed to read compressed data\n";
      free(src);
      return false;
    }

    size_t uncomp_size = szw;
    lzham_decompress_status_t status =
      lzham_decompress_memory(&params,
                              (lzham_uint8 *)(data + shift),
                              &uncomp_size,
                              static_cast<const lzham_uint8 *>(src),
                              comp_size,
                              nullptr);
    if (status != LZHAM_DECOMP_STATUS_SUCCESS) {
      std::cerr << "LZHAM: decompression failed\n";
      std::cerr << "uncomp_size=" << uncomp_size << "\n";
      std::cerr << "status=" << status << " =?= LZHAM_DECOMP_STATUS_SUCCESS="
                << LZHAM_DECOMP_STATUS_SUCCESS << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_NOT_FINISHED="
                << LZHAM_DECOMP_STATUS_NOT_FINISHED << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_HAS_MORE_OUTPUT="
                << LZHAM_DECOMP_STATUS_HAS_MORE_OUTPUT << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_NEEDS_MORE_INPUT="
                << LZHAM_DECOMP_STATUS_NEEDS_MORE_INPUT << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FIRST_SUCCESS_OR_FAILURE_CODE="
                << LZHAM_DECOMP_STATUS_FIRST_SUCCESS_OR_FAILURE_CODE << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FIRST_FAILURE_CODE="
                << LZHAM_DECOMP_STATUS_FIRST_FAILURE_CODE << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FAILED_INITIALIZING="
                << LZHAM_DECOMP_STATUS_FAILED_INITIALIZING << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FAILED_DEST_BUF_TOO_SMALL="
                << LZHAM_DECOMP_STATUS_FAILED_DEST_BUF_TOO_SMALL << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FAILED_EXPECTED_MORE_RAW_BYTES="
                << LZHAM_DECOMP_STATUS_FAILED_EXPECTED_MORE_RAW_BYTES << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FAILED_BAD_CODE="
                << LZHAM_DECOMP_STATUS_FAILED_BAD_CODE << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FAILED_ADLER32="
                << LZHAM_DECOMP_STATUS_FAILED_ADLER32 << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FAILED_BAD_RAW_BLOCK="
                << LZHAM_DECOMP_STATUS_FAILED_BAD_RAW_BLOCK << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FAILED_BAD_COMP_BLOCK_SYNC_CHECK="
                << LZHAM_DECOMP_STATUS_FAILED_BAD_COMP_BLOCK_SYNC_CHECK << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FAILED_BAD_ZLIB_HEADER="
                << LZHAM_DECOMP_STATUS_FAILED_BAD_ZLIB_HEADER << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FAILED_NEED_SEED_BYTES="
                << LZHAM_DECOMP_STATUS_FAILED_NEED_SEED_BYTES << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FAILED_BAD_SEED_BYTES="
                << LZHAM_DECOMP_STATUS_FAILED_BAD_SEED_BYTES << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_FAILED_BAD_SYNC_BLOCK="
                << LZHAM_DECOMP_STATUS_FAILED_BAD_SYNC_BLOCK << "\n";
      std::cerr << "LZHAM_DECOMP_STATUS_INVALID_PARAMETER="
                << LZHAM_DECOMP_STATUS_INVALID_PARAMETER << "\n";

      free(src);
      return false;
    }

    //B: a chunk that decompresses to nothing would loop for ever
    if (uncomp_size == 0 || uncomp_size > toReadSize) {
      free(src);
      return false;
    }
    shift += uncomp_size;
    toReadSize -= uncomp_size;
  }

  free(src);

  return true;
}

#endif //USE_LZHAM


/*
  B: readBRS() trusted every count and size of the file. A crafted or
  corrupt mesh could:
   - give an index buffer size near SIZE_MAX, which (size + 7) & ~7
     wrapped to 0: 8 bytes were allocated and @a size copied into them;
   - give an index buffer, a vertex count or a triangle count that do not
     match the decompressed data, which was then read past its end by the
     memcpy() of the vertices, or by the index decompressor, whose bit
     reader did no bounds checking;
   - decode triangle indices past the vertices, for whoever draws the mesh;
   - be truncated: the reads were checked with in.bad(), which a short
     read does not set (it sets failbit and eofbit).
  The decompressed buffer was also never freed.

  Every size is now checked against the layout writeBRS() produces --
  [size_t: index data size][index data][vertices][texcoords][normals] --
  before it is used, the bit reader cannot read past its buffer and says
  when the stream asked for more than it holds, every index is checked,
  every read is checked with !in, and the buffers are vectors. A file
  that fails any check gives false and an empty @a mesh. (Without index
  compression, the layout is [triangles][vertices][texcoords][normals].)

  B: the variant without LZHAM did not compile (it read into the vectors
  of the mesh as if they were pointers), and checked nothing of what it
  read. It is readBRSAux() too: its data, the rest of the file, is what
  LZHAM gives in the other variant, and decodeBRSData() checks it.
*/
namespace {

  template <typename T>
  bool
  readValue(std::istream &in, T &value)
  {
    in.read(reinterpret_cast<char *>(&value), sizeof(value));
    return static_cast<bool>(in);
  }

} //anonymous namespace

static bool
readBRSAux(std::ifstream &in, Mesh &mesh)
{
  BRSType type;
  if (!readHeader(in, type))
    return false;

  uint32_t numVertices = 0;
  uint32_t numTris = 0;
  if (!readValue(in, numVertices) || !readValue(in, numTris))
    return false;
  if (numVertices == 0 || numTris == 0)
    return false;

#ifdef USE_LZHAM
  size_t totalSize = 0;
  if (!readValue(in, totalSize))
    return false;
#else
  //the data is the rest of the file
  const uint64_t left = bytesLeft(in);
  if (left > std::numeric_limits<size_t>::max())
    return false;
  const size_t totalSize = static_cast<size_t>(left);
#endif //USE_LZHAM

  //what the counts imply, in 64 bits: none of this can overflow
  const uint64_t sv3 = uint64_t(numVertices) * 3 * sizeof(float);
  const uint64_t sv2 = uint64_t(numVertices) * 2 * sizeof(float);
  const uint64_t verticesSize =
    sv3 + ((type & TEXCOORDS) ? sv2 : 0) + ((type & NORMALS) ? sv3 : 0);
  //a compressed index or triangle is a code of a few bits and at most a
  // 5 byte variable length int per index: 32 bytes a triangle is a wide
  // upper bound. It only keeps the allocation below in proportion to the
  // counts; decodeBRSData() checks the layout exactly.
  const uint64_t maxIndicesSize = uint64_t(numTris) * 32 + 64;
  if (totalSize < sizeof(size_t) + verticesSize
      || totalSize > sizeof(size_t) + maxIndicesSize + verticesSize)
    return false;

#ifndef USE_LZHAM
  std::vector<unsigned char> buffer(totalSize);
  in.read(reinterpret_cast<char *>(buffer.data()),
          static_cast<std::streamsize>(totalSize));
  if (!in)
    return false;
#else
  //The counts can be 2^32-1 each, so the bound above still allows a
  // terabyte. The data is compressed in what is left of the file, and
  // compression does not multiply data without bound: the meshes of
  // data/Mesh expand 2 to 12 times. 1024 times is far above that, and caps
  // what a small file can make this allocate.
  const uint64_t MAX_EXPANSION = 1024;
  if (totalSize > bytesLeft(in) * MAX_EXPANSION)
    return false;

  std::vector<unsigned char> buffer(totalSize);

#ifdef USE_LZHAM_HIGHLEVEL

  //Warning: we do not check buffer size ! We consider that we only have one chunk of data

  uLong cmp_len = 0;
  lzham_uint32 dict_size_log2 = 0;
  lzham_uint32 table_update_rate = 0;
  if (!readValue(in, cmp_len) || !readValue(in, dict_size_log2)
      || !readValue(in, table_update_rate))
    return false;

  std::vector<unsigned char> compressed(cmp_len);
  in.read(reinterpret_cast<char *>(compressed.data()), cmp_len);
  if (!in)
    return false;

  uLong uncomp_len = totalSize;
  const int cmp_status =
    uncompress(buffer.data(), &uncomp_len, compressed.data(), cmp_len);
  if (cmp_status != Z_OK || totalSize != uncomp_len)
    return false;

#else
  //Use low level functions of LZHAM
  // (it seems we are able to write more compressed data, see writeBRS()).

  if (!readLZHAM(in, reinterpret_cast<char *>(buffer.data()), totalSize))
    return false;

#endif //USE_LZHAM_HIGHLEVEL
#endif //USE_LZHAM

  return decodeBRSData(type, numVertices, numTris, buffer.data(), totalSize, mesh);
}

static bool
decodeBRSDataAux(int type,
              uint32_t numVertices,
              uint32_t numTris,
              const unsigned char *data,
              size_t totalSize,
              Mesh &mesh)
{
  mesh.clear();
  if (numVertices == 0 || numTris == 0 || data == nullptr)
    return false;
  if (type != VERTICES
      && type != (VERTICES | TEXCOORDS)
      && type != (VERTICES | NORMALS)
      && type != (VERTICES | TEXCOORDS | NORMALS))
    return false;

  const uint64_t sv3 = uint64_t(numVertices) * 3 * sizeof(float);
  const uint64_t sv2 = uint64_t(numVertices) * 2 * sizeof(float);
  const uint64_t verticesSize =
    sv3 + ((type & TEXCOORDS) ? sv2 : 0) + ((type & NORMALS) ? sv3 : 0);

  const unsigned char *cBUF = data;

#ifndef USE_INDEXBUFFERCOMPRESSION
  {
    const uint64_t st3 = uint64_t(numTris) * 3 * sizeof(int32_t);
    if (totalSize != st3 + verticesSize)
      return false;

    mesh.allocateTriangles(numTris);
    memcpy(mesh.triangles.data(), cBUF, st3);
    cBUF += st3;
  }
#else
  {
    if (totalSize < sizeof(size_t) + verticesSize)
      return false;

    size_t size = 0;
    memcpy(&size, cBUF, sizeof(size));
    cBUF += sizeof(size);

    //the index data is what is left before the vertices
    if (size != totalSize - sizeof(size_t) - verticesSize)
      return false;
    //a triangle takes at least one bit: this caps the allocation below by
    // the data, rather than by a count a file can set to 2^32-1
    if (uint64_t(numTris) > uint64_t(size) * 8)
      return false;

    mesh.allocateTriangles(numTris);

    //cf readbitstream.h: the reader stops at the end of the index data,
    // and says if the decoder asked for more. The decoder says if the
    // format it reads is not one (it then decoded nothing).
    ReadBitstream rb(cBUF, size);
    if (!DecompressIndexBuffer(mesh.triangles.data(), mesh.numTriangles(), rb)
        || rb.Overrun())
      return false;
    cBUF += size;
  }
#endif //USE_INDEXBUFFERCOMPRESSION
  assert(mesh.numTriangles() == numTris);

  for (const uint32_t index : mesh.triangles) {
    if (index >= numVertices)
      return false;
  }

  mesh.allocateVertices(numVertices);
  memcpy(mesh.vertices.data(), cBUF, sv3);
  cBUF += sv3;

  if ((type & TEXCOORDS) != 0) {
    mesh.allocateTexCoords();
    memcpy(mesh.texCoords.data(), cBUF, sv2);
    cBUF += sv2;
  }

  if ((type & NORMALS) != 0) {
    mesh.allocateNormals();
    memcpy(mesh.normals.data(), cBUF, sv3);
    cBUF += sv3;
  }

  assert(static_cast<size_t>(cBUF - data) == totalSize);

  //B: the values were not checked: one NaN vertex made the bounding box of
  // the mesh NaN in Mesh::unitize(), and then every vertex; an infinite one
  // gave it a scale of 0; a NaN normal or texture coordinate, NaN colours
  const auto allFinite = [](const std::vector<float> &values) {
    return std::all_of(values.begin(), values.end(),
                       [](float v) { return std::isfinite(v); });
  };
  if (!allFinite(mesh.vertices) || !allFinite(mesh.texCoords) ||
      !allFinite(mesh.normals)) {
    return false;
  }

  assert(mesh.isValid());

  return true;
}

bool
decodeBRSData(int type,
              uint32_t numVertices,
              uint32_t numTris,
              const unsigned char *data,
              size_t totalSize,
              Mesh &mesh)
{
  bool ok = false;
  try {
    ok = decodeBRSDataAux(type, numVertices, numTris, data, totalSize, mesh);
  }
  catch (const std::bad_alloc &) {
    ok = false;
  }
  if (!ok)
    mesh.clear();
  return ok;
}

bool
readBRS(const std::string &filename, Mesh &mesh)
{
  mesh.clear();

  std::ifstream in(filename.c_str(), std::ios::in | std::ios::binary);
  if (!in) {
    return false;
  }

  bool ok = false;
  try {
    ok = readBRSAux(in, mesh);
  }
  catch (const std::bad_alloc &) {
    //counts that are consistent, but too large for this machine
    ok = false;
  }
  if (!ok) {
    mesh.clear();
  }
  return ok;
}

  /////////////////////////////////////////////////////////////

/*
  Puts in @a data what follows the counts in a BRS file, as
  decodeBRSData() takes it, before any LZHAM compression:
  [size_t: index data size][index data][vertices][texcoords][normals], or
  [triangles][vertices][texcoords][normals] without index compression.
  The compression of the indices reorders the vertices.

  B: each variant of writeBRS() made it: the one without LZHAM did not
  compile (it wrote the vectors of the mesh as if they were pointers), and
  the one with stored the values through a float * just after the index
  data, of any size: misaligned, which is undefined. The values of unused
  vertices were not written, and the file got what malloc() left there.
*/
static bool
encodeBRSData(const Mesh &mesh, std::vector<unsigned char> &data)
{
  const size_t numValues =
    size_t(mesh.numVertices()) *
    (3 + (mesh.hasTexCoords() ? 2 : 0) + (mesh.hasNormals() ? 3 : 0));

#ifndef USE_INDEXBUFFERCOMPRESSION

  const size_t trianglesSize = mesh.triangles.size() * sizeof(uint32_t);
  data.assign(trianglesSize + numValues * sizeof(float), 0);
  unsigned char *d = data.data();
  memcpy(d, mesh.triangles.data(), trianglesSize);
  d += trianglesSize;
  for (const std::vector<float> *values :
       { &mesh.vertices, &mesh.texCoords, &mesh.normals }) {
    if (values->empty()) {
      continue; //memcpy() of nullptr is undefined, even for 0 bytes
    }
    memcpy(d, values->data(), values->size() * sizeof(float));
    d += values->size() * sizeof(float);
  }

#else //USE_INDEXBUFFERCOMPRESSION

  const size_t initialBufferCapacity =
    4096; //arbitrary //should be a multiple of 8 and > 0
  WriteBitstream wb(initialBufferCapacity);
  const IndexBufferCompressionFormat format =
    IBCF_PER_TRIANGLE_PREFIX_ENTROPY; //IBCF_PER_TRIANGLE_1; //IBCF_AUTO;
  std::vector<uint32_t> vertexRemap(mesh.numVertices());
  CompressIndexBuffer(mesh.triangles.data(),
                      mesh.numTriangles(),
                      vertexRemap.data(),
                      mesh.numVertices(),
                      format,
                      wb);
  wb.Finish();

  //the exact size, all 0: unused vertices are left so
  const size_t size = wb.ByteSize();
  data.assign(sizeof(size) + size + numValues * sizeof(float), 0);
  unsigned char *d = data.data();
  memcpy(d, &size, sizeof(size));
  d += sizeof(size);
  memcpy(d, wb.RawData(), size);
  d += size;

  //@a values (@a n per vertex) at @a d, in the order of vertexRemap. The
  // values are copied with memcpy(): d is not aligned for floats.
  for (const std::vector<float> *values :
       { &mesh.vertices, &mesh.texCoords, &mesh.normals }) {
    if (values->empty()) {
      continue;
    }
    const uint32_t n = static_cast<uint32_t>(values->size() / mesh.numVertices());
    for (uint32_t i = 0; i < mesh.numVertices(); ++i) {
      const uint32_t newInd = vertexRemap[i];
      if (newInd != 0xFFFFFFFF) {
        assert(newInd < mesh.numVertices());
        memcpy(d + size_t(n) * newInd * sizeof(float),
               values->data() + size_t(n) * i, n * sizeof(float));
      }
    }
    d += values->size() * sizeof(float);
  }

#endif //USE_INDEXBUFFERCOMPRESSION

  assert(d == data.data() + data.size());
  return true;
}

bool
writeBRS(const std::string &filename, const Mesh &mesh)
{
  if (!mesh.isValid())
    return false;

  std::ofstream out(filename.c_str(), std::ios::out | std::ios::binary);
  if (!out) {
    return false;
  }

  const BRSType type =
    static_cast<BRSType>(VERTICES |
			 (mesh.hasTexCoords() ? TEXCOORDS : VERTICES) |
			 (mesh.hasNormals() ? NORMALS : VERTICES));

  const uint32_t header = HEADER | type;
  out.write((const char *)&header, sizeof(uint32_t));
  const uint32_t numVertices = mesh.numVertices();
  out.write((const char *)&numVertices, sizeof(uint32_t));
  const uint32_t numTriangles = mesh.numTriangles();
  out.write((const char *)&numTriangles, sizeof(uint32_t));
  if (!out)
    return false;

  std::vector<unsigned char> data;
  try {
    if (!encodeBRSData(mesh, data))
      return false;
  }
  catch (const std::bad_alloc &) {
    return false;
  }
  const size_t totalSize = data.size();

#ifndef USE_LZHAM

  out.write(reinterpret_cast<const char *>(data.data()),
            static_cast<std::streamsize>(totalSize));

#else //USE_LZHAM

#ifdef USE_LZHAM_HIGHLEVEL

  //use LZHAM higher level function
  // => we get less compression than with lower level functions

  //Warning: do not handle case where data must be split into chunks to be able to be compressed !!!

  unsigned char *BUFCOMP = nullptr;
  size_t totalSizeComp = 0;

  totalSizeComp = lzham_z_compressBound(totalSize);
  BUFCOMP = (unsigned char *)malloc(totalSizeComp);
  if (BUFCOMP == nullptr) {
    return false;
  }

  const int level = Z_BEST_COMPRESSION;

  uLong cmp_len = totalSizeComp;
  const int cmp_status = compress2(BUFCOMP, &cmp_len, data.data(), totalSize, level);
  if (cmp_status != Z_OK) {
    free(BUFCOMP);
    return false;
  }

  out.write((const char *)&totalSize, sizeof(totalSize));
  out.write((const char *)&cmp_len, sizeof(cmp_len));
  const lzham_uint32 dict_size_log2 = LZHAMTEST_DEFAULT_DICT_SIZE;
  out.write((const char *)&(dict_size_log2), sizeof(dict_size_log2));
  const lzham_uint32 table_update_rate = MY_LZHAM_TABLE_UPDATE_RATE;
  out.write((const char *)&(table_update_rate), sizeof(table_update_rate));
  out.write((const char *)BUFCOMP, cmp_len);

  free(BUFCOMP);

#ifndef NDEBUG
  std::cerr << "original size  =" << totalSize << "\n";
  std::cerr << "compressed size=" << cmp_len << "\n";
  std::cerr << "totalSizeComp=" << totalSizeComp << "\n";
#endif //NDEBUG

#else //USE_LZHAM_HIGHLEVEL

  //Use low level functions of LZHAM
  // (it seems we are able to write more compressed data, see writeBRS()).

  out.write((const char *)&totalSize, sizeof(totalSize));

  if (!writeLZHAM(out, (const char *)data.data(), totalSize)) {
    return false;
  }

#endif //USE_LZHAM_HIGHLEVEL
#endif //USE_LZHAM

  //B: was out.bad(), which a failed write does not always set
  out.flush();
  return static_cast<bool>(out);
}
