#ifndef DOCUMENTDEGRADATION_HPP
#define DOCUMENTDEGRADATION_HPP

#include <QObject>
#include <QImage>
#include <context/backgroundcontext.h>
#include <framework_global.h>

class FRAMEWORK_EXPORT DocumentDegradation : public QObject
{
  Q_OBJECT
 public:

  explicit DocumentDegradation(QObject *parent = 0):
    QObject(parent)
  {}
  
  virtual QImage getBackGround()
  {
    //B:TODO:DESIGN: have a "QImage Context::BackgroundContext::instance()->getCurrentBackgroundImage()" ???

    //B: was getPath() + getCurrentBackground(), but the current background
    // is an absolute path once a degradation has changed it (cf.
    // BackGroundChanger): the image was not found, and the bleed-through
    // then threw on the empty recto, which terminated the program.
    Context::BackgroundContext *context = Context::BackgroundContext::instance();
    const QString filename = context->getFilePath(context->getCurrentBackground());
    QImage background(filename);
    //background = background.convertToFormat(QImage::Format_RGB32);
    return background;
  }

 public slots :
  virtual QImage apply() = 0;

};

#endif // DOCUMENTDEGRADATION_HPP
