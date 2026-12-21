/*
  Core::ConfigurationManager keeps the settings of the application.

  B: the settings without a parent were never deleted, and another
  initialize() leaked the previous ones: QSettings writes its changes when
  it is deleted (or from an event loop), so the last ones could be lost.
  Settings with a parent deleted by it were still used.
*/

#include <catch2/catch_test_macros.hpp>

#include <QDir>
#include <QFile>
#include <QObject>
#include <QTemporaryDir>

#include "core/configurationmanager.h"

namespace {

  //the content of @a path, as written on disk (two QSettings of the same
  //file share their values in a process, written or not)
  QByteArray
  fileContent(const QString &path)
  {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
      return QByteArray();
    return file.readAll();
  }

} //namespace

TEST_CASE("The settings are written when initialize() is called again")
{
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  const QString first = QDir(dir.path()).filePath(QStringLiteral("first.ini"));
  const QString second = QDir(dir.path()).filePath(QStringLiteral("second.ini"));

  Core::ConfigurationManager::initialize(first);
  Core::ConfigurationManager::set(QStringLiteral("group"), QStringLiteral("key"), 42);
  REQUIRE(Core::ConfigurationManager::get(QStringLiteral("group"), QStringLiteral("key")).toInt() == 42);

  Core::ConfigurationManager::initialize(second);
  REQUIRE(fileContent(first).contains("key=42"));
  REQUIRE(Core::ConfigurationManager::get(QStringLiteral("group"), QStringLiteral("key")).isNull());

}

TEST_CASE("Settings deleted by their parent are no longer used")
{
  QTemporaryDir dir;
  REQUIRE(dir.isValid());
  const QString path = QDir(dir.path()).filePath(QStringLiteral("parent.ini"));

  auto parent = new QObject;
  Core::ConfigurationManager::initialize(path, parent);
  Core::ConfigurationManager::set(QStringLiteral("group"), QStringLiteral("key"), 7);
  delete parent;

  REQUIRE(Core::ConfigurationManager::get(QStringLiteral("group"), QStringLiteral("key")).isNull());
  Core::ConfigurationManager::set(QStringLiteral("group"), QStringLiteral("key"), 8); //nothing
}
