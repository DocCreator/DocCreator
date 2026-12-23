/*
  The contexts the application shares between its windows: the fonts
  (FontContext, FontChangedObservable), the current document
  (DocumentContext) and the active controller (AppContext).

  They are singletons: each test case puts them back as it found them,
  but the fonts, which it leaves empty.
*/

#include <functional>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "context/appcontext.h"
#include "context/documentcontext.h"
#include "context/fontchangedobservable.h"
#include "context/fontcontext.h"
#include "context/ifontchangedobserver.h"
#include "models/doc/document.h"
#include "models/font.h"
#include "mvc/icontroller.h"
#include "patterns/observer.h"


namespace {

  //Records what FontContext tells its observers when it notifies them
  struct FontContextObserver : public Patterns::Observer
  {
    struct Notification
    {
      bool fontChanged;
      bool currentFontModified;
      QString currentFontName;
    };
    std::vector<Notification> notifications;

    void update() override
    {
      const Context::FontContext *c = Context::FontContext::instance();
      notifications.push_back(
        { c->fontHasChanged(), c->fontCurrentModified(), c->getCurrentFontName() });
    }
  };

  //Empties the font context, and gives it an observer, for one test
  struct FontContextFixture
  {
    FontContextFixture()
    {
      context->clear();
      context->addObserver(&observer);
    }
    ~FontContextFixture()
    {
      context->removeObserver(&observer);
      context->clear();
    }

    Context::FontContext *context = Context::FontContext::instance();
    FontContextObserver observer;
  };

} //namespace


TEST_CASE( "Testing FontContext" )
{
  FontContextFixture f;
  Context::FontContext *context = f.context;
  REQUIRE( context->getNumberOfFonts() == 0 );
  REQUIRE( context->getCurrentFont() == nullptr );
  REQUIRE( context->getCurrentFontName().isEmpty() );

  auto *a = new Models::Font(QStringLiteral("a"));
  auto *b = new Models::Font(QStringLiteral("b"));
  REQUIRE( context->addFont(a) );
  REQUIRE( context->addFont(b) );
  REQUIRE( context->getNumberOfFonts() == 2 );
  REQUIRE( context->getFontNames() == QStringList({ QStringLiteral("a"), QStringLiteral("b") }) );
  REQUIRE( context->getFont(QStringLiteral("b")) == b );
  REQUIRE( context->getFont(QStringLiteral("c")) == nullptr );
  //adding fonts changes no current font: no notification
  REQUIRE( f.observer.notifications.empty() );

  SECTION("setCurrentFont notifies a change of font")
  {
    context->setCurrentFont(QStringLiteral("a"));
    REQUIRE( context->getCurrentFont() == a );
    REQUIRE( f.observer.notifications.size() == 1 );
    REQUIRE( f.observer.notifications[0].fontChanged );
    REQUIRE_FALSE( f.observer.notifications[0].currentFontModified );
    REQUIRE( f.observer.notifications[0].currentFontName == QStringLiteral("a") );
    //the flags are only set during the notification
    REQUIRE_FALSE( context->fontHasChanged() );
    REQUIRE_FALSE( context->fontCurrentModified() );

    //the current font again: it was modified
    context->setCurrentFont(QStringLiteral("a"));
    REQUIRE( f.observer.notifications.size() == 2 );
    REQUIRE( f.observer.notifications[1].currentFontModified );
  }

  SECTION("removing the current font makes another one current")
  {
    context->setCurrentFont(QStringLiteral("a"));
    f.observer.notifications.clear();

    std::unique_ptr<Models::Font> removed(context->removeFont(QStringLiteral("a")));
    REQUIRE( removed.get() == a ); //the caller's now
    REQUIRE( context->getNumberOfFonts() == 1 );
    REQUIRE( context->getCurrentFont() == b );
    REQUIRE( f.observer.notifications.size() == 1 );
    REQUIRE( f.observer.notifications[0].currentFontModified );
    REQUIRE( f.observer.notifications[0].currentFontName == QStringLiteral("b") );

    //the last one: no current font
    std::unique_ptr<Models::Font> last(context->removeFont(QStringLiteral("b")));
    REQUIRE( last.get() == b );
    REQUIRE( context->getCurrentFont() == nullptr );
    REQUIRE( context->getNumberOfFonts() == 0 );
  }

  SECTION("removing another font keeps the current one")
  {
    context->setCurrentFont(QStringLiteral("a"));
    f.observer.notifications.clear();

    std::unique_ptr<Models::Font> removed(context->removeFont(QStringLiteral("b")));
    REQUIRE( removed.get() == b );
    REQUIRE( context->getCurrentFont() == a );
    REQUIRE( f.observer.notifications.size() == 1 );
    REQUIRE_FALSE( f.observer.notifications[0].currentFontModified );
  }

  SECTION("removing an unknown font does nothing")
  {
    REQUIRE( context->removeFont(QStringLiteral("c")) == nullptr );
    REQUIRE( context->getNumberOfFonts() == 2 );
    REQUIRE( f.observer.notifications.empty() );
  }

  SECTION("clear removes every font, and notifies")
  {
    context->setCurrentFont(QStringLiteral("b"));
    f.observer.notifications.clear();

    context->clear(); //deletes a and b
    REQUIRE( context->getNumberOfFonts() == 0 );
    REQUIRE( context->getCurrentFont() == nullptr );
    REQUIRE( f.observer.notifications.size() == 1 );
    REQUIRE( f.observer.notifications[0].fontChanged );
    REQUIRE( f.observer.notifications[0].currentFontName.isEmpty() );
  }

  SECTION("fontPath is in the font directory, with the extension")
  {
    context->setVars(QStringLiteral("/some/fonts"), QStringLiteral(".bof"));
    REQUIRE( context->fontPath(QStringLiteral("a")) ==
             QDir(QStringLiteral("/some/fonts")).absoluteFilePath(QStringLiteral("a.bof")) );
    context->setCurrentFont(QStringLiteral("b"));
    REQUIRE( context->currentFontPath() == context->fontPath(QStringLiteral("b")) );
  }
}

TEST_CASE( "Testing FontContext::initialize" )
{
  FontContextFixture f;

  //two fonts, and files that are not of the extension
  QTemporaryDir dir;
  REQUIRE( dir.isValid() );
  const QDir fonts(QStringLiteral(FONTS_DIR)); //data/font of the sources
  for (const QString &name : { QStringLiteral("manto.bof"), QStringLiteral("montaigne.bof") }) {
    REQUIRE( QFile::copy(fonts.filePath(name), QDir(dir.path()).filePath(name)) );
  }
  {
    QFile other(QDir(dir.path()).filePath(QStringLiteral("notes.txt")));
    REQUIRE( other.open(QFile::WriteOnly) );
    other.write("not a font");
  }
  //a file of the extension that is not a font is skipped
  {
    QFile bad(QDir(dir.path()).filePath(QStringLiteral("broken.bof")));
    REQUIRE( bad.open(QFile::WriteOnly) );
    bad.write("not a font either");
  }

  f.context->initialize(dir.path(), QStringLiteral(".bof"));
  REQUIRE( f.context->getNumberOfFonts() == 2 );
  for (const QString &name : f.context->getFontNames()) {
    INFO( name.toStdString() );
    REQUIRE( f.context->getFont(name) != nullptr );
    REQUIRE( f.context->getFont(name)->getName() == name );
    REQUIRE( f.context->fontPath(name) ==
             QDir(dir.path()).absoluteFilePath(name + QStringLiteral(".bof")) );
  }
  //initialize() chooses no current font: the application does
  REQUIRE( f.context->getCurrentFont() == nullptr );

  //the same directory again: the fonts already there are not added twice
  f.context->initialize(dir.path(), QStringLiteral(".bof"));
  REQUIRE( f.context->getNumberOfFonts() == 2 );
}

namespace {

  struct FontChangedObserver : public Context::IFontChangedObserver
  {
    int count = 0;
    std::function<void()> action;

    void onFontChanged() override
    {
      ++count;
      if (action)
        action();
    }
  };

} //namespace

TEST_CASE( "Testing FontChangedObservable" )
{
  FontChangedObserver first, second;

  SECTION("an observer added twice is notified once")
  {
    Context::FontChangedObservable::add(&first);
    Context::FontChangedObservable::add(&first);
    Context::FontChangedObservable::add(nullptr); //ignored
    Context::FontChangedObservable::notifyFontChanged();
    REQUIRE( first.count == 1 );

    Context::FontChangedObservable::remove(&first);
    Context::FontChangedObservable::notifyFontChanged();
    REQUIRE( first.count == 1 );
  }

  SECTION("an observer removed during a notification is not notified")
  {
    Context::FontChangedObservable::add(&first);
    Context::FontChangedObservable::add(&second);
    first.action = [&second]() { Context::FontChangedObservable::remove(&second); };
    Context::FontChangedObservable::notifyFontChanged();
    REQUIRE( first.count == 1 );
    REQUIRE( second.count == 0 );
  }

  SECTION("removing an observer that is not there does nothing")
  {
    Context::FontChangedObservable::remove(&second);
    Context::FontChangedObservable::remove(nullptr);
    Context::FontChangedObservable::notifyFontChanged();
    REQUIRE( second.count == 0 );
  }

  Context::FontChangedObservable::remove(&first);
  Context::FontChangedObservable::remove(&second);
}

TEST_CASE( "Testing DocumentContext" )
{
  Context::DocumentContext *context = Context::DocumentContext::instance();
  Doc::Document *const previousDocument = context->getCurrentDocument();
  const QString previousPath = context->getCurrentDocumentPath();
  const bool previousModified = context->modified();

  Doc::Document document;
  context->setCurrentDocumentPath(QStringLiteral("/somewhere/doc.xml"));
  REQUIRE_FALSE( context->isNewDocument() );

  //a new current document has no path yet
  context->setCurrentDocument(&document);
  REQUIRE( context->getCurrentDocument() == &document );
  REQUIRE( context->isNewDocument() );
  REQUIRE( context->getCurrentDocumentPath().isEmpty() );

  context->setCurrentDocumentPath(QStringLiteral("/somewhere/doc.xml"));
  REQUIRE( context->getCurrentDocumentPath() == QStringLiteral("/somewhere/doc.xml") );
  REQUIRE_FALSE( context->isNewDocument() );
  context->setNewDocument();
  REQUIRE( context->isNewDocument() );

  context->setModified(true);
  REQUIRE( context->modified() );
  context->setModified(false);
  REQUIRE_FALSE( context->modified() );

  context->setCurrentDocument(previousDocument);
  context->setCurrentDocumentPath(previousPath);
  context->setModified(previousModified);
}

TEST_CASE( "Testing AppContext" )
{
  Context::AppContext *context = Context::AppContext::instance();
  REQUIRE( context == Context::AppContext::instance() );
  Mvc::IController *const previous = context->getActiveController();

  Mvc::IController controller;
  context->setActiveController(&controller);
  REQUIRE( context->getActiveController() == &controller );
  context->setActiveController(nullptr);
  REQUIRE( context->getActiveController() == nullptr );

  context->setActiveController(previous);
}
