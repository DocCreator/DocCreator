/*
  Every test program runs in a directory of its own, made in the temporary
  directory of the system when it starts, and removed when it ends.

  B: the tests wrote the files of a relative name (tmp_*) in the directory
  of the build where ctest runs them, and left them there when they failed;
  and a run that was killed left them for the next run, which found what it
  did not expect (testFileUtils then failed until they were removed by
  hand). A directory of its own is not shared with another program, nor
  with a later run.

  It is compiled in every test program (cf doccreator_add_test() in
  tests/CMakeLists.txt): the object below is made before main().
*/

#include <filesystem>
#include <random>
#include <string>
#include <system_error>

namespace {

  class TestWorkingDirectory
  {
  public:
    TestWorkingDirectory()
    {
      namespace fs = std::filesystem;
      std::error_code ec;
      const fs::path base = fs::temp_directory_path(ec);
      if (ec) {
        return; //the test runs where it is
      }
      std::random_device random;
      for (int i = 0; i < 100 && m_dir.empty(); ++i) {
        const fs::path dir = base / ("DocCreatorTest-" + std::to_string(random()));
        if (fs::create_directory(dir, ec) && !ec) {
          m_dir = dir;
        }
      }
      if (m_dir.empty()) {
        return;
      }
      m_previous = fs::current_path(ec);
      if (!ec) {
        fs::current_path(m_dir, ec);
      }
      if (ec) {
        fs::remove(m_dir, ec);
        m_dir.clear();
      }
    }

    ~TestWorkingDirectory()
    {
      if (m_dir.empty()) {
        return;
      }
      std::error_code ec;
      std::filesystem::current_path(m_previous, ec);
      std::filesystem::remove_all(m_dir, ec);
    }

    TestWorkingDirectory(const TestWorkingDirectory &) = delete;
    TestWorkingDirectory &operator=(const TestWorkingDirectory &) = delete;

  private:
    std::filesystem::path m_dir;
    std::filesystem::path m_previous;
  };

  const TestWorkingDirectory workingDirectory;

} //namespace
