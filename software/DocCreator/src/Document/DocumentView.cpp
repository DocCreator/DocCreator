#include "DocumentView.hpp"

#include "DocumentController.hpp"
#include "GraphicView.hpp"
#include "TextView.hpp"
#include "VirtualKeyboard/KeyboardController.hpp"

DocumentView::DocumentView(Mvc::IController *controller)
  : ADocumentView<Doc::Document>(controller)
  , _textView(nullptr)
  , _graphicView(nullptr)
  , _keyboardController(nullptr)
{
  DocumentController *c = static_cast<DocumentController *>(getController());
  if (c != nullptr) {
    c->setView(this);
  }
}

void
DocumentView::setTextView(TextView *view)
{
  _textView = view;
}
void
DocumentView::setGraphicView(GraphicView *view)
{
  _graphicView = view;
}

void
DocumentView::setKeyboardController(KeyboardController *keyboardController)
{
  _keyboardController = keyboardController;
}

void
DocumentView::clear()
{
  if (_graphicView != nullptr) {
    _graphicView->clear();
  }

  if (_textView != nullptr) {
    _textView->clear();
  }
}

void
DocumentView::print(QPrinter *printer)
{
  if (_graphicView != nullptr) {
    _graphicView->print(printer);
  }
}

bool
DocumentView::saveToImage(const QString &path)
{
  if (_graphicView == nullptr)
    return false;
  return _graphicView->saveToImage(path);
}

QImage
DocumentView::toQImage(DocRenderFlags flags)
{
  if (_graphicView != nullptr)
    return _graphicView->toQImage(flags);
  return QImage();
}

QSize
DocumentView::getImageSize()
{
  if (_graphicView != nullptr) {
    return _graphicView->getImageSize();
  }
  return QSize();
}

void
DocumentView::setOffset(int value)
{
  if (_graphicView != nullptr) {
    _graphicView->setOffset(value);
  }
  if (_textView != nullptr) {
    _textView->setOffset(value);
  }
}
void
DocumentView::keyPressEvent(QKeyEvent *e)
{
  if (_keyboardController != nullptr) {
    _keyboardController->keyPressEvent(e);
  }
}
void
DocumentView::keyReleaseEvent(QKeyEvent *e)
{
  if (_keyboardController != nullptr) {
    _keyboardController->keyReleaseEvent(e);
  }
}

/* protected methods */
void
DocumentView::load()
{
  Doc::Document *document = getElement();
  if (document == nullptr) {
    return;
  }
  /*
    if(_textView!=nullptr)
        _textView->drawElement(dynamic_cast<DocTextBlock*>(document->currentBlock()));
    if(_graphicView!=nullptr)
        _graphicView->drawElement(document);*/
}

void
DocumentView::draw(bool complete)
{
  Doc::Document *document = getElement();

  //B: the text view was given the current block only when it was a text
  // block: after a document switch, or with an image block current, it
  // kept a pointer to the block of the previous document, deleted since,
  // and still showed its text. It is given nullptr then, which
  // TextView::draw() clears.
  if (_textView != nullptr) {
    Doc::DocTextBlock *tb = nullptr;
    if (document != nullptr) {
      tb = dynamic_cast<Doc::DocTextBlock *>(document->currentBlock());
    }
    _textView->drawElement(tb, complete);
  }

  if (document == nullptr) {
    return;
  }

  if (_graphicView != nullptr) {
    _graphicView->drawElement(document, complete);
  }
}
