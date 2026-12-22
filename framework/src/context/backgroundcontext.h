#ifndef BACKGROUNDCONTEXT_H
#define BACKGROUNDCONTEXT_H

#include <QList>
#include <QString>
#include <framework_global.h>
#include <patterns/observable.h>
#include <patterns/singleton.h>

namespace Context {

using BackgroundList = QList<QString>;

class FRAMEWORK_EXPORT BackgroundContext
  : public Patterns::Observable
  , public Patterns::Singleton<BackgroundContext>
{
public:
  static void initialize(const QString &path);
  static BackgroundContext *instance();

  BackgroundContext(const BackgroundContext &) = delete;
  BackgroundContext &operator=(const BackgroundContext &) = delete;

  QString getCurrentBackground() const;
  QString getPath() const;
  //file of the background @a background: in getPath(), unless it is an
  // absolute path (a background made by the application, cf BackGroundChanger)
  QString getFilePath(const QString &background) const;
  bool changed() const;
  void setChanged(bool changed);
  void setCurrentBackground(const QString &backgroundName);
  BackgroundList getBackgrounds() const;
  void addBackground(const QString &background);

  //the folder of the backgrounds imported by the user (cf
  // DocCreator::importBackground()), in the data folder of the user
  static QString importedPath();
  //adds the backgrounds of importedPath(), with their absolute paths
  void addImportedBackgrounds();

  void clear();

  //all of the context: its folder, its backgrounds and the current one
  struct State
  {
    QString path;
    BackgroundList backgrounds;
    QString currentBackground;
  };
  State state() const;
  //puts @a state back, as it was: the backgrounds added since are removed
  void restore(const State &state);

private:
  //B: the constructor was public: another instance could be made, beside
  // the one of instance(), that the application would not see
  BackgroundContext();

  void setPath(const QString &path);

private:
  static BackgroundContext *_instance;
  bool _changed;
  QString _path;
  QString _currentBackground;
  BackgroundList _backgroundList;
};
}

#endif // BACKGROUNDCONTEXT_H
