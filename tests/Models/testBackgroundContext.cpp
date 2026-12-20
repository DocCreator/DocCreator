/*
  BackgroundContext::state() and restore(), with which the generation
  assistant puts back the backgrounds of the main window.

  B: the assistant saved the backgrounds and the current one, not the
  folder, which it changes: the main window then looked for its
  backgrounds in the folder chosen in the assistant. They were added to the
  ones of the assistant, which were not removed.
*/

#include <catch2/catch_test_macros.hpp>

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>

#include "context/backgroundcontext.h"

namespace {

  void
  touch(const QDir &dir, const QString &name)
  {
    QFile file(dir.filePath(name));
    REQUIRE(file.open(QFile::WriteOnly));
  }

} //namespace

TEST_CASE("BackgroundContext::restore puts the folder and the list back")
{
  QTemporaryDir main;
  QTemporaryDir other;
  REQUIRE(main.isValid());
  REQUIRE(other.isValid());
  touch(QDir(main.path()), QStringLiteral("a.png"));
  touch(QDir(main.path()), QStringLiteral("b.png"));
  touch(QDir(other.path()), QStringLiteral("c.png"));

  Context::BackgroundContext *context = Context::BackgroundContext::instance();
  context->clear();
  Context::BackgroundContext::initialize(main.path());
  context->setCurrentBackground(QStringLiteral("a.png"));
  const QString mainPath = context->getPath();
  const Context::BackgroundList mainList = context->getBackgrounds();
  REQUIRE(mainList.size() == 2);

  const Context::BackgroundContext::State saved = context->state();

  //what the assistant does
  context->clear();
  Context::BackgroundContext::initialize(other.path());
  context->setCurrentBackground(QStringLiteral("c.png"));
  REQUIRE(context->getPath() != mainPath);

  context->restore(saved);
  REQUIRE(context->getPath() == mainPath);
  REQUIRE(context->getBackgrounds() == mainList);
  REQUIRE(context->getCurrentBackground() == QStringLiteral("a.png"));
  REQUIRE(context->getFilePath(QStringLiteral("a.png")) ==
          QDir(main.path()).filePath(QStringLiteral("a.png")));
  REQUIRE(context->changed());

  context->clear();
}

TEST_CASE("BackgroundContext::addImportedBackgrounds adds absolute paths")
{
  //importedPath() is then in a folder for the tests, not the one of the user
  QStandardPaths::setTestModeEnabled(true);
  const QDir imported(Context::BackgroundContext::importedPath());
  REQUIRE(QDir().mkpath(imported.path()));
  touch(imported, QStringLiteral("imported.png"));
  touch(imported, QStringLiteral("notAnImage.txt"));

  QTemporaryDir main;
  REQUIRE(main.isValid());
  touch(QDir(main.path()), QStringLiteral("a.png"));

  Context::BackgroundContext *context = Context::BackgroundContext::instance();
  context->clear();
  Context::BackgroundContext::initialize(main.path());
  context->addImportedBackgrounds();

  const QString importedFile = imported.absoluteFilePath(QStringLiteral("imported.png"));
  REQUIRE(context->getBackgrounds() ==
          Context::BackgroundList{ QStringLiteral("a.png"), importedFile });
  //not in the folder of the context
  REQUIRE(context->getFilePath(importedFile) == importedFile);

  context->clear();
  REQUIRE(QDir(imported).removeRecursively());
  QStandardPaths::setTestModeEnabled(false);
}
