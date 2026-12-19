#include "DocumentToXMLExporter.hpp"

#include <QDebug>

#include "context/documentcontext.h"
#include "iomanager/documentfilemanager.h"

int DocumentToXMLExporter::_nb = 0;

void
DocumentToXMLExporter::toXML()
{
  QString filepath(_path);
  filepath.append("/");
  filepath.append("truth_");
  if (_numberWidth <= 0) {
    filepath.append(QString::number(_nb));
  }
  else {
    filepath.append(QString("%1").arg(_nb, _numberWidth, 10, QChar('0')));
  }
  filepath.append(".od");

  /*
    B: the number was only incremented after a successful write, while
    RandomDocumentExporter, which writes the image of the same document,
    increments its own number in any case: after one failed write, the
    ground truth of image_<n>.png was truth_<n-1>.od. The number is the one
    of the document, whether it was written or not.
  */
  ++_nb;

  const bool saveOk = IOManager::DocumentFileManager::documentToXml(
    Context::DocumentContext::instance()->getCurrentDocument(), filepath);
  if (! saveOk) {
    qWarning() << "DocumentToXMLExporter: unable to write" << filepath;
    return;
  }
  Context::DocumentContext::instance()->setCurrentDocumentPath(filepath);
}

void
DocumentToXMLExporter::setNumberWidth(int width)
{
  _numberWidth = width;
}
