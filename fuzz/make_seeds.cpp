/*
  Writes the seeds of the fuzz targets: small files that their readers
  accept, so that a run starts from inputs that reach the whole of a
  reader, within the -max_len of fuzz/README.txt.

    make_seeds dataDirectory fontSeedsDirectory brsSeedsDirectory maxLen

  B: the seeds were the fonts of data/font and two meshes of data/Mesh: 80
  to 570 KB, when the recommended -max_len is 64 KB. libFuzzer cuts a
  longer input to -max_len, and the readers refused what was left after
  its first part. There was no seed for the XML font reader.

  The seeds are written by the writers of the project, so that they
  follow the formats. Each one is read back, and checked to be no longer
  than maxLen: the program fails otherwise, and the build with it.

  Font seeds: a few characters of data/font/BMTcomplete.bof, in .bof and
  .of, and a character above U+FFFF (a surrogate pair in a QString).
  Mesh seeds: a small grid, with and without texture coordinates and
  normals, as .brs files for readBRS(), and as the decompressed data that
  fuzz_brs also gives to decodeBRSData() (the type and the two counts in
  9 bytes, then the data): random bytes rarely get through LZHAM, and the
  index decoder is reached from there.
*/

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <QCoreApplication>
#include <QFileInfo>
#include <QString>
#include <QStringList>

#include "iomanager/fontfilemanager.h"
#include "models/character.h"
#include "models/characterdata.h"
#include "models/font.h"

#include "Mesh.hpp"
#include "brs.hpp"
#include "IndexBufferCompression/indexbuffercompression.h"
#include "IndexBufferCompression/writebitstream.h"

namespace {

  //cf BRSType in brs.cpp
  const int VERTICES = 1;
  const int TEXCOORDS = 2;
  const int NORMALS = 4;

  int numErrors = 0;

  void
  error(const std::string &message)
  {
    std::cerr << "make_seeds: " << message << "\n";
    ++numErrors;
  }

  //checks that @a filename was written and is at most @a maxLen bytes
  bool
  checkSize(const QString &filename, qint64 maxLen)
  {
    const QFileInfo info(filename);
    if (!info.exists()) {
      error("not written: " + filename.toStdString());
      return false;
    }
    if (info.size() > maxLen) {
      error(filename.toStdString() + " has " + std::to_string(info.size()) +
            " bytes, more than " + std::to_string(maxLen));
      return false;
    }
    std::cout << "  " << filename.toStdString() << ": " << info.size()
              << " bytes\n";
    return true;
  }

  //------------------------------------------------------------------ fonts

  /*
    Adds to @a font a copy of the character @a value of @a source, with at
    most @a maxVersions of its images.
  */
  void
  copyCharacter(const Models::Font &source,
                const QString &value,
                int maxVersions,
                Models::Font &font)
  {
    const Models::Character *c = source.getCharacter(value);
    if (c == nullptr || !c->hasCharacterData()) {
      return;
    }
    auto *copy = new Models::Character(value,
                                       c->getUpLine(),
                                       c->getBaseLine(),
                                       c->getLeftLine(),
                                       c->getRightLine());
    int n = 0;
    for (const Models::CharacterData *cd : c->getAllCharacterData()) {
      if (n++ == maxVersions) {
        break;
      }
      copy->add(new Models::CharacterData(cd->getImage(), cd->getId()));
    }
    font.addCharacter(copy);
  }

  //writes @a font as @a base.bof and @a base.of, and reads them back
  void
  writeFontSeeds(const Models::Font &font, const QString &base, qint64 maxLen)
  {
    const int numCharacters = font.getCharacters().size();

    const QString bof = base + QStringLiteral(".bof");
    if (!IOManager::FontFileManager::fontToBinary(&font, bof)) {
      error("unable to write " + bof.toStdString());
    } else if (checkSize(bof, maxLen)) {
      const Models::Font *read = IOManager::FontFileManager::readFont(bof);
      if (read == nullptr || read->getCharacters().size() != numCharacters) {
        error("not read back: " + bof.toStdString());
      }
      delete read;
    }

    const QString of = base + QStringLiteral(".of");
    if (!IOManager::FontFileManager::fontToXml(&font, of)) {
      error("unable to write " + of.toStdString());
    } else if (checkSize(of, maxLen)) {
      const Models::Font *read = IOManager::FontFileManager::readFont(of);
      if (read == nullptr || read->getCharacters().size() != numCharacters) {
        error("not read back: " + of.toStdString());
      }
      delete read;
    }
  }

  void
  writeFontSeeds(const QString &dataDirectory,
                 const QString &seedsDirectory,
                 qint64 maxLen)
  {
    const QString sourceFile =
      dataDirectory + QStringLiteral("/font/BMTcomplete.bof");
    const Models::Font *source =
      IOManager::FontFileManager::readFont(sourceFile);
    if (source == nullptr) {
      error("unable to read " + sourceFile.toStdString());
      return;
    }

    //a lower case letter with a descender, others, a capital, a punctuation
    const QStringList values = { QStringLiteral("a"), QStringLiteral("e"),
                                 QStringLiteral("g"), QStringLiteral("A"),
                                 QStringLiteral(".") };

    {
      Models::Font font(QStringLiteral("seed"));
      for (const QString &value : values) {
        copyCharacter(*source, value, 2, font);
      }
      //a character above U+FFFF, with the images of the first one
      const char32_t astral = 0x1D49C; //MATHEMATICAL SCRIPT CAPITAL A
      const QString astralValue = QString::fromUcs4(&astral, 1);
      for (const QString &value : values) {
        const Models::Character *c = source->getCharacter(value);
        if (c != nullptr && c->hasCharacterData()) {
          const Models::CharacterData &cd = *c->getAllCharacterData().front();
          auto *copy = new Models::Character(astralValue,
                                             c->getUpLine(),
                                             c->getBaseLine(),
                                             c->getLeftLine(),
                                             c->getRightLine());
          copy->add(new Models::CharacterData(cd.getImage(), cd.getId()));
          font.addCharacter(copy);
          break;
        }
      }
      if (font.getCharacters().size() < 2) {
        error("too few characters found in " + sourceFile.toStdString());
      }
      writeFontSeeds(font, seedsDirectory + QStringLiteral("/font_small"),
                     maxLen);
    }

    {
      Models::Font font(QStringLiteral("one"));
      copyCharacter(*source, values.front(), 1, font);
      writeFontSeeds(font, seedsDirectory + QStringLiteral("/font_one"),
                     maxLen);
    }

    delete source;
  }

  //----------------------------------------------------------------- meshes

  //@return a grid of @a w x @a h cells, with the data of @a type
  Mesh
  makeGrid(uint32_t w, uint32_t h, int type)
  {
    Mesh m;
    m.allocateVertices((w + 1) * (h + 1));
    if (type & TEXCOORDS) {
      m.allocateTexCoords();
    }
    if (type & NORMALS) {
      m.allocateNormals();
    }
    for (uint32_t y = 0; y <= h; ++y) {
      for (uint32_t x = 0; x <= w; ++x) {
        const uint32_t i = y * (w + 1) + x;
        m.vertices[3 * i + 0] = static_cast<float>(x);
        m.vertices[3 * i + 1] = static_cast<float>(y);
        m.vertices[3 * i + 2] = 0.1f * static_cast<float>((x * y) % 3);
        if (type & TEXCOORDS) {
          m.texCoords[2 * i + 0] = static_cast<float>(x) / static_cast<float>(w);
          m.texCoords[2 * i + 1] = static_cast<float>(y) / static_cast<float>(h);
        }
        if (type & NORMALS) {
          m.normals[3 * i + 0] = 0.f;
          m.normals[3 * i + 1] = 0.f;
          m.normals[3 * i + 2] = 1.f;
        }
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
        *t++ = i0;
        *t++ = i1;
        *t++ = i3;
        *t++ = i0;
        *t++ = i3;
        *t++ = i2;
      }
    }
    return m;
  }

  /*
    @return what fuzz_brs gives to decodeBRSData(): the type and the two
    counts of @a m, then its data as readBRS() has it once decompressed
    (cf writeBRS()): the size of the compressed index buffer, the buffer,
    then the vertices, texture coordinates and normals, in the order the
    compression gave them.
  */
  std::vector<unsigned char>
  decodedData(const Mesh &m, int type)
  {
    const uint32_t numVertices = m.numVertices();
    const uint32_t numTriangles = m.numTriangles();

    WriteBitstream wb(4096);
    std::vector<uint32_t> remap(numVertices);
    CompressIndexBuffer(m.triangles.data(),
                        numTriangles,
                        remap.data(),
                        numVertices,
                        IBCF_PER_TRIANGLE_PREFIX_ENTROPY,
                        wb);
    wb.Finish();
    const size_t indicesSize = wb.ByteSize();

    std::vector<unsigned char> bytes(9);
    bytes[0] = static_cast<unsigned char>(type);
    memcpy(&bytes[1], &numVertices, sizeof(numVertices));
    memcpy(&bytes[5], &numTriangles, sizeof(numTriangles));

    const auto append = [&bytes](const void *p, size_t size) {
      const auto *b = static_cast<const unsigned char *>(p);
      bytes.insert(bytes.end(), b, b + size);
    };
    append(&indicesSize, sizeof(indicesSize));
    append(wb.RawData(), indicesSize);

    //@return @a values, of @a n per vertex, in the order of the compression
    const auto remapped = [&](const std::vector<float> &values, uint32_t n) {
      std::vector<float> out(values.size(), 0.f);
      for (uint32_t i = 0; i < numVertices; ++i) {
        if (remap[i] != 0xFFFFFFFF) {
          for (uint32_t k = 0; k < n; ++k) {
            out[n * remap[i] + k] = values[n * i + k];
          }
        }
      }
      return out;
    };
    const std::vector<float> v = remapped(m.vertices, 3);
    append(v.data(), v.size() * sizeof(float));
    if (type & TEXCOORDS) {
      const std::vector<float> tc = remapped(m.texCoords, 2);
      append(tc.data(), tc.size() * sizeof(float));
    }
    if (type & NORMALS) {
      const std::vector<float> n = remapped(m.normals, 3);
      append(n.data(), n.size() * sizeof(float));
    }
    return bytes;
  }

  void
  writeBRSSeeds(const QString &seedsDirectory, qint64 maxLen)
  {
    const int types[] = { VERTICES,
                          VERTICES | TEXCOORDS,
                          VERTICES | NORMALS,
                          VERTICES | TEXCOORDS | NORMALS };
    for (const int type : types) {
      const Mesh m = makeGrid(4, 3, type);

      const QString brs =
        seedsDirectory + QStringLiteral("/grid_%1.brs").arg(type);
      if (!writeBRS(brs.toStdString(), m)) {
        error("unable to write " + brs.toStdString());
      } else if (checkSize(brs, maxLen)) {
        Mesh read;
        if (!readBRS(brs.toStdString(), read) ||
            read.numVertices() != m.numVertices() ||
            read.numTriangles() != m.numTriangles()) {
          error("not read back: " + brs.toStdString());
        }
      }

      const QString decoded =
        seedsDirectory + QStringLiteral("/grid_%1.decoded").arg(type);
      const std::vector<unsigned char> bytes = decodedData(m, type);
      {
        std::ofstream out(decoded.toStdString(), std::ios::binary);
        out.write(reinterpret_cast<const char *>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
        if (!out) {
          error("unable to write " + decoded.toStdString());
          continue;
        }
      }
      if (checkSize(decoded, maxLen)) {
        Mesh read;
        if (!decodeBRSData(type, m.numVertices(), m.numTriangles(),
                           bytes.data() + 9, bytes.size() - 9, read) ||
            read.numTriangles() != m.numTriangles()) {
          error("not decoded back: " + decoded.toStdString());
        }
      }
    }
  }

} //namespace

int
main(int argc, char *argv[])
{
  if (argc != 5) {
    std::cerr << "Usage: " << argv[0]
              << " dataDirectory fontSeedsDirectory brsSeedsDirectory maxLen\n";
    return EXIT_FAILURE;
  }
  //QImage, which the font readers and writers use, needs an application
  QCoreApplication app(argc, argv);

  const QString dataDirectory = QString::fromLocal8Bit(argv[1]);
  const QString fontSeeds = QString::fromLocal8Bit(argv[2]);
  const QString brsSeeds = QString::fromLocal8Bit(argv[3]);
  const qint64 maxLen = std::atoll(argv[4]);

  std::cout << "Font seeds:\n";
  writeFontSeeds(dataDirectory, fontSeeds, maxLen);
  std::cout << "Mesh seeds:\n";
  writeBRSSeeds(brsSeeds, maxLen);

  return numErrors == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
