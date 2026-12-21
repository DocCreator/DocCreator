#ifndef GUARDED_HPP
#define GUARDED_HPP

#include <exception>

#include <QMessageBox>
#include <QObject>
#include <QString>
#include <QWidget>

/*
  Runs @a f, which calls the degradation library, and @return whether it
  did not throw. An exception is reported in a message box of @a parent,
  titled @a title.

  B: the library throws std::invalid_argument or cv::Exception on what it
  refuses. Qt 6 is built without exceptions: one going through a slot ended
  the program, and the unsaved document with it, before anything could
  catch it (QApplication::notify() included). The apply slots of DocCreator
  catch theirs; the previews of the dialogs and of the wizard go through
  this.
*/
template <typename F>
bool
runGuarded(QWidget *parent, const QString &title, F &&f)
{
  try {
    f();
    return true;
  }
  catch (const std::exception &e) {
    QMessageBox::warning(parent,
                         title,
                         QObject::tr("The degradation failed: %1")
                           .arg(QString::fromLocal8Bit(e.what())));
  }
  return false;
}

#endif //GUARDED_HPP
