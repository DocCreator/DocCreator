#define NOMINMAX //for Visual

#include "OCRDialog.hpp"
#include "ui_OCRDialog.h"

#include <algorithm> //min
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <unordered_set>
#include <unordered_map>

#include <QDebug>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHash>
#include <QMessageBox>
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QTableView>
#include <QTextStream>

#include <Utils/convertor.h>
#include <leptonica/allheaders.h>
#include <tesseract/baseapi.h>

#include "opencv2/imgproc/imgproc.hpp"

#include "Baseline.hpp"
#include "Binarization.hpp"

#include "core/configurationmanager.h"
#include "iomanager/fontfilemanager.h"
#include "models/character.h"
#include "models/characterdata.h"
#include "models/font.h"
#include "appconstants.h"

//#include "tesseract_config.h" //TESSERACT_TESSDATA_PARENT_DIR;

//#define WRITE_BASELINES true

#if WRITE_BASELINES
#include <opencv2/highgui/highgui.hpp>
#endif //WRITE_BASELINES

static const int IMG_WIDTH = 500;
static const int IMG_HEIGHT = 680;
static const cv::Scalar SELECTED_BLUE = cv::Scalar(255, 0, 0);

static const int NUM_COLUMNS = 3;

static const QString DEFAULT_FONT_NAME = QStringLiteral("ocrFont");

OCRDialog::OCRDialog(QWidget *parent)
  : QDialog(parent)
  , ui(new Ui::OCRDialog)
  , m_table(nullptr)
  , m_currentIndex(0)
{
  ui->setupUi(this);
  ui->originalLabel->installEventFilter(this);

  updateOkButton(0);
}

OCRDialog::~OCRDialog()
{
  delete ui;
}

void
OCRDialog::setParameters(const QString &tessdataDir,
                         const QString &language)
{
  m_tessdataDir = tessdataDir;
  m_language = language;
}

bool
OCRDialog::eventFilter(QObject *watched, QEvent *event)
{
  // Add an event to detect the click on the image to update the preview area
  QLabel *label = qobject_cast<QLabel *>(watched);
  //B: with no letter (tesseract not initialized), the label had no pixmap:
  // the position was divided by a width of 0, and the infinity converted
  // to int (undefined)
  if (label != nullptr && event->type() == QEvent::MouseButtonPress &&
      !m_font.empty()) {
    const QMouseEvent *k = (QMouseEvent *)event;

#if (QT_VERSION < QT_VERSION_CHECK(5, 15, 0))

    const int pixmapWidth = ui->originalLabel->pixmap()->width();
    const int pixmapHeight = ui->originalLabel->pixmap()->height();
#else
    const QPixmap p = ui->originalLabel->pixmap(Qt::ReturnByValueConstant());
    const int pixmapWidth = p.width();
    const int pixmapHeight = p.height();
#endif
    if (pixmapWidth <= 0 || pixmapHeight <= 0) {
      return QDialog::eventFilter(watched, event);
    }
    
    const double xmouse =
      static_cast<int>((static_cast<double>(k->pos().x()) / pixmapWidth) *
            m_originalImg.width());
    const double ymouse =
      static_cast<int>((static_cast<double>(k->pos().y()) / pixmapHeight) *
            m_originalImg.height());

    //B:TODO:OPTIM: check if the click is in the global bounding box of all letters ? It would avoid to search each letter.
    
    for (int i = 0; i < (int)m_font.size(); ++i) {
      const FontLetter &f = m_font[i];

      // We check if the click is inside a known bounding box
      if (f.rect.contains(cv::Point(xmouse, ymouse))) {
        m_currentIndex = i;
        m_currentLetter = f;
	
	updateView();
        return QDialog::eventFilter(watched, event);
      }
    }
  }
  return QDialog::eventFilter(watched, event);
}

bool
OCRDialog::init(const QImage &ori, const QImage &bin)
{
  setOriginalImage(ori);
  setBinarizedImage(bin);
  const bool ok = process();
  updateAlphabet();
  return ok;
}

void
OCRDialog::setOriginalImage(const QImage &img)
{
  // Initializa the image and launch the process
  m_originalImg = img;
}

void
OCRDialog::setBinarizedImage(const QImage &img)
{
  m_binarizedImg = img;
}

static double MASK_THRESHOLD = 20;

cv::Mat
OCRDialog::getLetterViewFromMask(const cv::Mat &original,
                                 const cv::Mat &mask) const
{
  // We extract the image
  cv::Mat mask_tmp;
  cv::threshold(mask, mask_tmp, MASK_THRESHOLD, 1, cv::THRESH_BINARY_INV);

  cv::Mat letter;
  original.copyTo(letter);
  cv::add(letter, 100, letter);
  //cv::threshold(letter, letter, 237, 237, cv::THRESH_TRUNC);

  original.copyTo(letter, mask_tmp);
  return letter;
}

cv::Mat
OCRDialog::getImageFromMask(const cv::Mat &original,
                            const cv::Mat &mask,
                            int background_value) const
{
  // We extract the image
  cv::Mat mask_tmp;
  cv::threshold(mask, mask_tmp, MASK_THRESHOLD, 1, cv::THRESH_BINARY_INV);

  cv::Mat letter(mask_tmp.rows, mask_tmp.cols, original.type());
  letter.setTo(
    cv::Scalar(background_value, background_value, background_value));

  original.copyTo(letter, mask_tmp);

  return letter;
}

QImage
OCRDialog::getQImageFromMask(const cv::Mat &original,
                             const cv::Mat &mask,
                             QRgb backgroundColor) const
{
  QImage qimg(original.cols, original.rows, QImage::Format_ARGB32);

  int rows = original.rows;
  int cols = original.cols;
  if (original.isContinuous() && mask.isContinuous() &&
      static_cast<size_t>(qimg.bytesPerLine()) == sizeof(int) * cols) {
    cols *= rows;
    rows = 1;
  }

  assert(original.type() == CV_8UC3);
  assert(mask.type() == CV_8UC1);

  for (int i = 0; i < rows; ++i) {
    const uchar *m = mask.ptr<uchar>(i);
    const cv::Vec3b *o = original.ptr<cv::Vec3b>(i);
    QRgb *d = reinterpret_cast<QRgb *>(qimg.scanLine(i));

    for (int j = 0; j < cols; ++j) {
      if (m[j] <= MASK_THRESHOLD) {
        const cv::Vec3b &c = o[j];
        d[j] = qRgba(c[2], c[1], c[0], 255); //BGR
      } else {
        d[j] = backgroundColor;
      }
    }
  }

  return qimg;
}

#include <cstring> //strcmp
#include <iostream>
#include <clocale>

namespace {

  /*
    Sets a locale category to "C" for as long as it is alive, and puts the
    previous value back.

    Some versions of Tesseract require LC_NUMERIC to be "C": 3.03 prints
    "Error: Illegal min or max specification!" from Init(), and 4.0 asserts
    in the TessBaseAPI constructor itself ("!strcmp(locale, \"C\")", cf
    baseapi.cpp:209). Each of the two call sites below has its own version
    condition and its own category, kept as they were.

    setlocale() changes the locale of the whole process, and it was never
    put back: one OCR run and every QString::number(), printf("%f") and
    std::stod() of the rest of the session used a decimal point instead of
    whatever the user had, for as long as the application ran. The
    LC_ALL branch also changed LC_CTYPE, LC_COLLATE and LC_TIME with it.

    Tesseract and OpenCV both throw, so the restore belongs in a
    destructor and not at the end of the function.
  */
  class ScopedCLocale
  {
  public:
    explicit ScopedCLocale(int category)
      : m_category(category)
    {
      //the condition both call sites used: LC_NUMERIC is what Tesseract
      //looks at, whatever category is then set
      const char *numeric = std::setlocale(LC_NUMERIC, nullptr);
      if (numeric == nullptr || std::strcmp(numeric, "C") == 0) {
	return; //nothing to change, nothing to restore
      }

      /*
	For LC_ALL, setlocale() gives back a composite string naming every
	category; it is made to be handed back to setlocale(), which is
	how the whole locale is restored below.
      */
      const char *previous = std::setlocale(m_category, nullptr);
      if (previous == nullptr) {
	return;
      }
      const std::string saved = previous;

      if (std::setlocale(m_category, "C") == nullptr) {
	return; //refused: nothing was changed
      }
      m_saved = saved;

      std::cerr << "Warning: changing the locale from " << m_saved
		<< " to C for Tesseract\n";
    }

    ~ScopedCLocale()
    {
      if (! m_saved.empty()) {
	std::setlocale(m_category, m_saved.c_str());
      }
    }

    ScopedCLocale(const ScopedCLocale &) = delete;
    ScopedCLocale &operator=(const ScopedCLocale &) = delete;

  private:
    int m_category;
    std::string m_saved; //empty when there is nothing to put back
  };

} //namespace

bool
OCRDialog::process()
{
  m_font.clear();
  m_validatedFont.clear();
  //B: a new run (init() called again) kept the letter of the previous
  // image, and its alphabet and similar letters, indices in the previous
  // symbols: with no symbol found, the rectangle of the letter, out of this
  // image, made OpenCV throw in updateView(), and the alphabet was read
  // there, out of the new symbols (an assert in Debug)
  m_currentLetter = FontLetter();
  m_alphabet.clear();
  m_similarList.clear();
  updateOkButton(0);  
  
  cv::Mat src(Convertor::getCvMat(m_binarizedImg));
  cv::Mat original(Convertor::getCvMat(m_originalImg));
  cv::Mat tmp;
  cvtColor(src, tmp, cv::COLOR_BGR2GRAY);

  std::vector<cv::Vec4i> baselines_tmp = m_baselines;
  Baseline::computeBaselines(tmp, baselines_tmp);

  /* Tesseract processing */

#ifdef TESSERACT_VERSION
  std::cerr<<"TESSERACT_VERSION="<<TESSERACT_VERSION<<"\n";
#endif //TESSERACT_VERSION
  //With tesseract 3.03.02-3 on Ubuntu 14.04, TESSERACT_VERSION is not defined

  /*
    The guard has to outlive @a tess: with tesseract 4.0.0 it is the
    constructor that asserts, and the destructor runs with the locale
    still set because it is declared first.

    On Ubuntu 19.04, with tesseract 4.0.0 (version=262144), the
    constructor tesseract::TessBaseAPI::TessBaseAPI() fails with
    "!strcmp(locale, \"C\"):Error:Assert failed:in file baseapi.cpp, line
    209". On Ubuntu 18.04 LTS with the same version there is no such
    error.

    On Ubuntu 14.04.1 with tesseract 3.03.02-3, which does not define
    TESSERACT_VERSION, Init() fails instead:
    "Error: Illegal min or max specification!" then
    "\"Fatal error encountered!\" == NULL:Error:Assert failed:in file
    globaloc.cpp, line 75". On Ubuntu 16.04 with tesseract 3.04 and the
    same locale there is no such error.
  */
#if TESSERACT_VERSION == 262144
  const ScopedCLocale cLocale(LC_ALL);
#elif ! defined(TESSERACT_VERSION)
  const ScopedCLocale cLocale(LC_NUMERIC);
#endif

  tesseract::TessBaseAPI tess;
  //tess.SetVariable("tessedit_char_whitelist", "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");

  //B: "tessdata" was appended to the member, so a second call to
  // process() asked for ".../tessdatatessdata".
  //B: "tessdata" was appended to a parent directory, and the directory
  // TESSDATA_PREFIX gives tesseract 4 and 5, the tessdata directory
  // itself, gave no language. The member is the tessdata directory, which
  // tesseract 4 and 5 take; tesseract 3 takes its parent, and appends
  // "tessdata/".
#if TESSERACT_VERSION >= 262144
  const QString tessdataDir = m_tessdataDir;
#else
  const QString tessdataDir = QFileInfo(m_tessdataDir).absolutePath() + '/';
#endif

  //B: toLatin1(): a path with characters out of Latin-1 (a user name on
  // Windows) was mangled, and tesseract did not find its data
  const QByteArray datapathBA = tessdataDir.toLocal8Bit();
  const char *datapath = datapathBA.constData();
  const QByteArray languageBA = m_language.toLatin1();
  const char *language = languageBA.constData();

  std::cerr << "ocr datapath=" << datapath << "\n";
  std::cerr << "ocr language=" << language << "\n";

  const int tessInitFailed =
    tess.Init(datapath, language, tesseract::OEM_DEFAULT);

  if (tessInitFailed == 0) {

    tess.SetPageSegMode(tesseract::PSM_SPARSE_TEXT);

    tess.SetImage(static_cast<uchar *>(tmp.data), tmp.cols, tmp.rows, 1, tmp.cols);
    //tess.GetUTF8Text();
    tess.Recognize(0);

    tesseract::ResultIterator *ri = tess.GetIterator();

#if WRITE_BASELINES
    cv::Mat base;
    original.copyTo(base);

    {
      for (int i = 0; i < (int)baselines_tmp.size(); ++i) {
        cv::Vec4i l = baselines_tmp[i];
        double angle = atan2(l[1] - l[3], l[0] - l[2]);
        if (fabs(angle) > 3)
          cv::line(base,
                   cv::Point(l[0], l[1]),
                   cv::Point(l[2], l[3]),
                   cv::Scalar(50, 255, 50));
      }

      cv::imwrite("myBaselinesLol.png", base);
      base = cv::Mat::zeros(src.rows, src.cols, src.type());
      original.copyTo(base);
    }
#endif //WRITE_BASELINES

    // For each detected Symbol
    if (ri != nullptr) {

      do {

        // We get the corresponding guessed character
        const char *symbol = ri->GetUTF8Text(tesseract::RIL_SYMBOL);

        if (symbol != nullptr && strcmp("\"", symbol) != 0) {

#if WRITE_BASELINES
          if (ri->IsAtBeginningOf(tesseract::RIL_TEXTLINE)) {
            int x1, y1, x2, y2;
            ri->Baseline(tesseract::RIL_TEXTLINE, &x1, &y1, &x2, &y2);
            cv::line(base,
                     cv::Point(x1, y1),
                     cv::Point(x2, y2),
                     cv::Scalar(255, 0, 0));
          }
#endif //WRITE_BASELINES

          // Bounding box computation
          int x1, y1, x2, y2;
          ri->BoundingBox(tesseract::RIL_SYMBOL, &x1, &y1, &x2, &y2);
          const cv::Rect r = cv::Rect(cv::Point(x1, y1), cv::Point(x2, y2));

          // Tesseract baseline extraction
          ri->Baseline(tesseract::RIL_SYMBOL, &x1, &y1, &x2, &y2);

          // Tesseract confidence determination
          const float conf = ri->Confidence(tesseract::RIL_SYMBOL);

          // We extract the image
          //cv::Mat mask = src(r);
          cv::Mat mask;
          original(r).copyTo(mask);

          // Then the object is created
          FontLetter fl;
          fl.binarization_step = Binarization::binarize(mask, mask);
          fl.mask = mask;
          fl.label = QString::fromUtf8(symbol);


          const int b2 = Baseline::getBaseline(r, baselines_tmp);
          fl.baseline2 = b2 - r.y;
          fl.baseline = (int)((y1 + y2) / 2 - r.y);

          fl.GT_baseline = static_cast<int>((fl.baseline2 + fl.baseline) / 2);
          fl.confidence = conf;
          fl.rect = r;
          //fl.checked = false; //already done by constructor

          // And pushed to the list
          m_font.push_back(fl);
        }
        delete[] symbol;

      } while ((ri->Next(tesseract::RIL_SYMBOL)));

      if (! m_font.empty())
        m_currentLetter = m_font[0];

      delete ri;
    }

#if WRITE_BASELINES
    cv::imwrite("tessBaselines.png", base);
#endif //WRITE_BASELINES

    m_currentIndex = 0;
    //B:TODO: no need to update m_currentLetter ???

    updateView();
  }
  else {

    //B: the failure went to stderr only, and the empty dialog was shown;
    // it is now reported to the caller, cf init()
    std::cerr<<"ERROR: tesseract initialization failed\n";
    std::cerr <<" TESSERACT_VERSION="<<tesseract::TessBaseAPI::Version()<<"\n";
    return false;
  }
  return true;
}

void
OCRDialog::updateTableLetters()
{
  //B:TODO: get current selection before update/clear !?

  const int row = ui->tableLetters->currentRow();
  
  ui->tableLetters->clear();
  ui->tableLetters->setRowCount(0);
  ui->tableLetters->setColumnCount(1);

  QStringList horzHeaders;
  horzHeaders << QStringLiteral("Similar symbols"); //B:TODO: not enough space to display the whole text on Ubuntu 18.04
  ui->tableLetters->setHorizontalHeaderLabels(horzHeaders);

  // We take the list of letters with the same label (sorted by confidence)
  m_similarList = getSimilarLetters(m_currentLetter.label);

  // And display them in the table
  for (const int ind : m_similarList) {
    assert(ind >= 0 && ind < (int)m_font.size());
    const FontLetter &f = m_font[ind];
    QTableWidgetItem *thumb = new QTableWidgetItem();
    thumb->setData(
      Qt::DecorationRole,
      QPixmap::fromImage(Convertor::getQImage(f.mask).scaled(20, 20)));
    thumb->setTextAlignment(Qt::AlignCenter);

    ui->tableLetters->insertRow(ui->tableLetters->rowCount());
    ui->tableLetters->setItem(ui->tableLetters->rowCount() - 1, 0, thumb);
    ui->tableLetters->item(ui->tableLetters->rowCount() - 1, 0)
      ->setBackground(getConfidenceColor(f.confidence));
  }

  //B:TODO: set selection
  if (row < ui->tableLetters->rowCount()) {
    ui->tableLetters->setCurrentCell(row, 0);
  }
  else {
    if (ui->tableLetters->rowCount() > 0) {
      ui->tableLetters->setCurrentCell(0, 0); //B:TODO: select the first with a proba < 100 ?
    }
  }
  
}

/*
  Return index of fontLetter @a f in alphabet.
  If not found, m_alphabet.size() is returned.
 */
int
OCRDialog::indexOfLetterInAlphabet(const QString &label) const
{
  int index = static_cast<int>(m_alphabet.size());
  const int asz = (int)m_alphabet.size();
  for (int j = 0; j < asz; ++j) {
    const int ind = m_alphabet[j].index;
    assert(ind >= 0 && ind < (int)m_font.size());
    const FontLetter &fl = m_font[ind];
    if (label == fl.label) {
      index = j;
      break;
    }
  }
  return index;
}

/*
  Return true if the letters was added to m_validatedFont.
  False otherwise.
*/
/*
bool
OCRDialog::isLetterAdded(const QString &label) const
{
  for (const FontLetter &fl : m_validatedFont) {
    if (fl.label == label)
      return true;
  }
  return false;
}
*/

int
OCRDialog::frequencyInValidatedFont(const QString &label) const
{
  int freq = 0;
  for (const FontLetter &fl : m_validatedFont) {
    if (fl.label == label)
      ++freq;
  }
  return freq;
}

void
OCRDialog::on_fontComboBox_currentFontChanged(QFont)
{
  updateAlphabet();
}

void
OCRDialog::updateAlphabet()
{
  int row = ui->tableAlphabet->currentRow();
  int col = ui->tableAlphabet->currentColumn();
  
  ui->tableAlphabet->clear();
  ui->tableAlphabet->setRowCount(0);
  ui->tableAlphabet->setColumnCount(NUM_COLUMNS);
  ui->tableAlphabet->verticalHeader()->setVisible(false);
  m_alphabet.clear();

  // We fill the alphabet
  for (int i = 0; i < (int)m_font.size(); ++i) {
    FontLetter &f = m_font[i];

    const int indexA = indexOfLetterInAlphabet(f.label);
    if (indexA < (int)m_alphabet.size()) {
      //label already in alphabet, we just increase its frequency
      m_alphabet[indexA].frequencyFont++;
    }
    else {
      //label is not in the alphabet, it is added with a frequency of one.
      const int freqValidated = frequencyInValidatedFont(f.label);
      m_alphabet.emplace_back(i, 1, freqValidated);

      //B:TODO:we have to store one more field : the number of instance added to m_validateFont.
    }
  }

  //We sort by alphabetical order (make more sens than by frequency order)
  std::sort(m_alphabet.begin(),
	    m_alphabet.end(),
	    [this](const AlphabetInfo &c1, const AlphabetInfo &c2) {
	      //return c1.frequencyFont > c2.frequencyFont; //sort by frequency of letter
	      assert((size_t)(c1.index) < m_font.size());
	      assert((size_t)(c2.index) < m_font.size());
	      return m_font[c1.index].label < m_font[c2.index].label; //sort by alphabetical order
	    });

  // We fill the QTable
  QFont qtFont = ui->fontComboBox->currentFont();
  for (int j = 0; j < (int)m_alphabet.size(); ++j) {
    QTableWidgetItem *thumb = new QTableWidgetItem();
    //B:REM: using html text in QTableWidgetItem::setText() does not work. We would need to code a delegate ?

    QString text = m_font[m_alphabet[j].index].label + QString(" (") + QString::number(m_alphabet[j].frequencyFont) + QString(")");

    const bool letterAlreadyAdded = (m_alphabet[j].frequencyValidatedFont > 0); //isLetterAdded(m_font[m_alphabet[j].index].label);
    if (letterAlreadyAdded) 
      text += QString(" [")+QString::number(m_alphabet[j].frequencyValidatedFont)+QString("]");

    thumb->setFont(qtFont);
    thumb->setText(text);

    //B:TODO:we have to display one more field : the number of instance added to m_validateFont.

    //TODO:OPTIM: set number of rows at once (setRowCount() ?)
    if (j % NUM_COLUMNS == 0)
      ui->tableAlphabet->insertRow(ui->tableAlphabet->rowCount());

    ui->tableAlphabet->setItem(ui->tableAlphabet->rowCount() - 1, j % NUM_COLUMNS, thumb);

    /*
    if (j % 2 == 0)
      ui->tableAlphabet->item(ui->tableAlphabet->rowCount() - 1, j % NUM_COLUMNS)
        ->setBackground(QColor(235, 235, 239));
    */
    if (letterAlreadyAdded) {
      ui->tableAlphabet->item(ui->tableAlphabet->rowCount() - 1, j % NUM_COLUMNS)
	->setBackground(QColor(100, 255, 100));
    }
    
  }

  ui->tableAlphabet->horizontalHeader()->adjustSize();

  if (ui->tableAlphabet->rowCount() > 0) {
    if (row==-1
	|| col ==-1
	|| row >= ui->tableAlphabet->rowCount()
	|| col >= ui->tableAlphabet->columnCount()) {
      const size_t indexA = indexOfLetterInAlphabet(m_currentLetter.label);
      if (indexA < m_alphabet.size()) {
	row = int(indexA/NUM_COLUMNS);
	col = int(indexA-row*NUM_COLUMNS);
      }
      else {
	row = 0;
	col = 0;
      }
    }
    ui->tableAlphabet->setCurrentCell(row, col);
  }
  
}

void
OCRDialog::setLetterLabel(const QString &s)
{
  ui->letterLabel->setFont(ui->fontComboBox->currentFont());
  ui->letterLabel->setText(s);
  //qDebug()<<"setLetterLabel("<<s<<")";
}

//B:TODO: clean up this code
void
OCRDialog::updateView()
{
  cv::Mat thumb = Convertor::getCvMat(m_originalImg);

  /*
    B: when tesseract finds no symbol (a page without text), the current
    letter has an empty rectangle and mask: its views were made from empty
    images, which the Debug build of OpenCV asserts on
    (cv::Mat::elemSize()). There is no letter to show.
  */
  if (m_currentLetter.rect.empty()) {
    ui->thumbnailImage->clear();
    ui->thumbnailOriginalImage->clear();
  }
  else {
    // Draw the baseline on the thumbnail
    cv::Mat image =
      getImageFromMask(thumb(m_currentLetter.rect), m_currentLetter.mask);

    // (+ borders to display it clearer)
    cv::copyMakeBorder(
      image, image, 3, 3, 3, 3, cv::BORDER_CONSTANT, cv::Scalar(237, 237, 237));

    if (m_currentLetter.baseline > image.rows)
      cv::copyMakeBorder(image,
                         image,
                         0,
                         m_currentLetter.baseline - image.rows + 3,
                         0,
                         0,
                         cv::BORDER_CONSTANT,
                         cv::Scalar(237, 237, 237));

    cv::line(image,
             cv::Point(0, m_currentLetter.baseline + 3),
             cv::Point(image.cols - 1, m_currentLetter.baseline + 3),
             cv::Scalar(50, 220, 50),
             1);

    QImage img = Convertor::getQImage(image);

    // Set the images
    ui->thumbnailImage->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    ui->thumbnailImage->setText(tr("thumbnail"));
    ui->thumbnailImage->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    ui->thumbnailImage->setPixmap(QPixmap::fromImage(
      img.scaled(200, 200, Qt::KeepAspectRatio, Qt::FastTransformation)));

    // Set the original image
    cv::Mat ori_img = thumb(m_currentLetter.rect);
    cv::copyMakeBorder(ori_img,
                       ori_img,
                       3,
                       3,
                       3,
                       3,
                       cv::BORDER_CONSTANT,
                       cv::Scalar(237, 237, 237));

    if (m_currentLetter.baseline > ori_img.rows) //B: was image.rows, already extended
      cv::copyMakeBorder(ori_img,
                         ori_img,
                         0,
                         m_currentLetter.baseline - ori_img.rows + 3,
                         0,
                         0,
                         cv::BORDER_CONSTANT,
                         cv::Scalar(237, 237, 237));

    QImage ori_img2 = Convertor::getQImage(ori_img);
    ui->thumbnailOriginalImage->setFrameStyle(QFrame::Panel | QFrame::Sunken);
    ui->thumbnailOriginalImage->setText(tr("original thumbnail"));
    ui->thumbnailOriginalImage->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    ui->thumbnailOriginalImage->setPixmap(QPixmap::fromImage(
      ori_img2.scaled(200, 200, Qt::KeepAspectRatio, Qt::FastTransformation)));
  }

  // Set the label
  setLetterLabel(m_currentLetter.label);

  /*
    B: the spin boxes were set with their signals on: a new value ran
    on_baselineSpinBox_valueChanged(), which ran this function again from
    the middle of it, and on_binarizationSpinBox_valueChanged(), which
    binarized the letter again from its threshold, and ran this function
    again too; so did the "smoothed" box, through on_smoothed_toggled().
    They only show the values of the letter here.
  */
  {
    const QSignalBlocker baselineBlocker(ui->baselineSpinBox);
    const QSignalBlocker binarizationBlocker(ui->binarizationSpinBox);
    // Set the baseline value
    ui->baselineSpinBox->setValue(m_currentLetter.baseline);
    // Set the binarization threshold value
    ui->binarizationSpinBox->setValue(m_currentLetter.binarization_step);
  }

  // Draw a rectangle on the image over the selected component
  if (! m_currentLetter.rect.empty())
    cv::rectangle(thumb, m_currentLetter.rect, cv::Scalar(0, 0, 255), 3);

  {
    const QSignalBlocker smoothedBlocker(ui->smoothed); //cf above
    ui->smoothed->setChecked(m_currentLetter.checked);
  }

  updateTableLetters();
  if (ui->tableLetters->currentRow()==-1 && ui->tableLetters->rowCount()>0)
    ui->tableLetters->setCurrentCell(0, 0);


  //Set currentLetter as current cell in tableAlphabet
  if (! m_alphabet.empty()) {
    const int indexA = indexOfLetterInAlphabet(m_currentLetter.label);
    assert((size_t)indexA < m_alphabet.size());
    const int row = indexA/NUM_COLUMNS;
    const int col = indexA-row*NUM_COLUMNS;
    ui->tableAlphabet->setCurrentCell(row, col);
  }

  // Highlight the symbols in the image with the same label
  for (const int ind : m_similarList) {
    assert(ind >= 0 && ind < (int)m_font.size());
    const FontLetter &f = m_font[ind];
    const cv::Mat roi = thumb(f.rect);
    cv::Mat color(roi.size(), CV_8UC3, cv::Scalar(250, 150, 0));
    const double alpha = 0.2;

    cv::addWeighted(color, alpha, roi, 1 - alpha, 0, roi);
  }

  // Set the image
  ui->originalLabel->setFrameStyle(QFrame::Panel | QFrame::Sunken);
  ui->originalLabel->setText(tr("Original Image"));
  ui->originalLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  ui->originalLabel->setPixmap(
    QPixmap::fromImage(Convertor::getQImage(thumb).scaled(
      IMG_WIDTH, IMG_HEIGHT, Qt::KeepAspectRatio, Qt::FastTransformation)));
}

QColor
OCRDialog::getConfidenceColor(float conf) const
{
  // Returns a color from a confidence value (between 0-100)
  QColor color(230, 230, 230);
  if (conf < 60)
    color = QColor(255, 215, 215);
  else if (conf < 80)
    color = QColor(250, 250, 250);
  else if (conf >= 85 && conf < 100)
    color = QColor(215, 255, 215);
  else if (conf >= 100)
    color = QColor(100, 255, 100);

  return color;
}

/*
   Returns a sorted vector of the symbols with the same label @a label.
   Returns also the related index of each letter
   The letters are sorted by decreasing confidence of the guessed label
*/
std::vector<int>
OCRDialog::getSimilarLetters(const QString &label) const
{
  struct IndiceConfidence
  {
    IndiceConfidence(int i=0, float c=0.f) :
      indice(i), confidence(c)
    {}
    
    int indice;
    float confidence;
  };
  
  // Get symbols with same label
  std::vector<IndiceConfidence> list;

  const size_t sz = m_font.size();
  for (size_t i = 0; i < sz; ++i) {
    const FontLetter f = m_font[i];
    if (f.label == label) {
      list.emplace_back(IndiceConfidence((int)i, f.confidence));
    }
  }

  // Sort them by decreasing confidence
  //B:REM
  //We need stable sort here, because in on_tableAlphabet_cellClicked()
  // we keep the first instance in m_font with the highest confidence.
  std::stable_sort(list.begin(),
	    list.end(),
	    [](IndiceConfidence c1, IndiceConfidence c2) {
	      return c1.confidence > c2.confidence;
	    });

  // We select only the n-firsts (where n is given by the user)
  const size_t size = std::min((int)list.size(), m_maxNumberOfSymbols);
  std::vector<int> croplist(size);
  for (size_t i = 0; i < size; ++i) {
    croplist[i] = list[i].indice;
  }
  return croplist;
}

/*
std::vector<OCRDialog::FontLetter> OCRDialog::getFinalFont() const
{
  int spacing_w =0, spacing_h = 0;
  int sum = 0;
  std::vector<FontLetter> finalFont;
  for (int i=0; i<(int)m_alphabet.size(); ++i) {

    const int ind = m_alphabet[i].index;
    const FontLetter &fl = m_font[ind];

    const std::vector<int> sim = getSimilarLetters(fl.label);
    for (int ind2 : sim) {

      const FontLetter &fls = m_font[ind2];
      finalFont.push_back(fls);
      spacing_w += fls.rect.width;
      spacing_h += fls.rect.height;
      ++sum;
    }
  }

  //Add space letter

  spacing_w = static_cast<int>(spacing_w / (float)sum + 0.5f);
  spacing_h = static_cast<int>(spacing_h / (float)sum + 0.5f);

  FontLetter space;
  space.binarization_step = 0;
  space.mask = cv::Mat::ones(spacing_h, spacing_w, CV_8U);
  space.label = " ";
  space.baseline2 = spacing_h;
  space.baseline = spacing_h;

  space.GT_baseline = spacing_h;
  space.confidence = 100;
  space.rect = cv::Rect(0, 0, spacing_w, spacing_h);
  space.checked = false;

  finalFont.insert(finalFont.begin(), space);

  return finalFont;
}
*/

void
OCRDialog::on_tableLetters_clicked(const QModelIndex &index)
{
  // Change the current letter
  if (index.isValid()) {
    m_currentIndex = m_similarList[index.row()];
    m_currentLetter = m_font[m_currentIndex];
  }

  updateView();
}

void
OCRDialog::on_baselineSpinBox_valueChanged(int arg1)
{
  // update baseline value
  m_currentLetter.baseline = arg1;
  updateView();
}

size_t
OCRDialog::countCharacters() const
{
  QHash<QString, bool> characters; //used as an unordered_set of QStrings
  for (const FontLetter &f : m_validatedFont)
    characters[f.label] = true;
  return characters.size();
}

void
OCRDialog::on_apply_clicked()
{
  if (m_font.empty())
    return;

  assert(m_currentIndex >= 0 && m_currentIndex < (int)m_font.size());

  // Modify the label and set the confidence to 100%
  m_currentLetter.label = ui->letterLabel->text(); //ui->letterLabel->text().toUtf8().constData();
  m_currentLetter.confidence = 100;
  m_font[m_currentIndex] = m_currentLetter;

  m_validatedFont.push_back(m_currentLetter);

  /*
    B: a symbol relabelled with a letter that was not in the alphabet was
    added to the font, but not counted: the number of characters shown and
    the OK button were not updated (OK stayed disabled if it was the first
    one), nor was the navigation to the next letter done. The alphabet is
    rebuilt then, which counts the letters of m_validatedFont.
  */
  const size_t indA = indexOfLetterInAlphabet(m_currentLetter.label);
  if (indA < m_alphabet.size()) {
    m_alphabet[indA].frequencyValidatedFont += 1;
  }
  else {
    updateAlphabet();
  }
  const size_t numCharacters = countCharacters();
  ui->infoFont->setText(tr("%1 character(s) added to font").arg(numCharacters));
  updateOkButton(numCharacters);
  
  
  //B:TODO: NO: we should not change the m_currentIndex if we have not added all the letters instances to the font.
  
  // Switch to the next symbol
  const int fontSize = static_cast<int>(m_font.size());
  if (fontSize == 0)
    return;
#if 0
  if (++m_currentIndex >= fontSize)
    m_currentIndex = 0;
#else
  const int row = ui->tableLetters->currentRow();
  if (row+1 < ui->tableLetters->rowCount()) {
    //not on last row
    ui->tableLetters->setCurrentCell(row+1, 0);
    const int newRow = ui->tableLetters->currentRow();
    assert((size_t)(newRow) < m_similarList.size());
    const int newCurrentIndex = m_similarList[newRow];
    assert((size_t)(newCurrentIndex) < m_font.size());
    m_currentIndex = newCurrentIndex;
  }
  else {
    //we go on the next letter in the alphabet
    size_t ind = indexOfLetterInAlphabet(m_currentLetter.label);
    if (ind < m_alphabet.size()) { //B:TODO: assert ???  //letter is in the font !
      assert(m_font[m_alphabet[ind].index].label == m_currentLetter.label);
      ind +=1;
      if (ind >= m_alphabet.size()) {
	ind = 0;
      }
      if (ind < m_alphabet.size()) {
	const int newCurrentIndex = m_alphabet[ind].index;
	assert((size_t)(newCurrentIndex) < m_font.size());
	m_currentIndex = newCurrentIndex;
	const int lrow = static_cast<int>(ind/NUM_COLUMNS);
	const int lcol = static_cast<int>(ind%NUM_COLUMNS);
	ui->tableAlphabet->setCurrentCell(lrow, lcol);
	ui->tableLetters->setCurrentCell(0, 0); //to have the right selection on the next updateView()/updateTableLetters()
      }
    }
    
  }
#endif
  
  m_currentLetter = m_font[m_currentIndex];

  updateView();

  updateAlphabet();
}

void
OCRDialog::updateOkButton(size_t numCharacters)
{
  const bool enabled = (numCharacters > 0);
  ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(enabled);
}

void
OCRDialog::on_letterLabel_textChanged()
{
  // Update the label
  m_currentLetter.label = ui->letterLabel->text(); //ui->letterLabel->text().toUtf8().constData();
}

void
OCRDialog::on_deleteButton_clicked()
{
  if (m_font.empty())
    return;

  // Remove the symbol from the font
  //B: the row m_currentIndex of tableLetters was removed, but its rows are
  // the similar symbols, not the font (updateTableLetters() rebuilds it
  // anyway); and updateView() ran before updateAlphabet(), with the font
  // indices of m_alphabet stale after the erase: one past the end of
  // m_font was read, and the wrong letter selected in the alphabet. The
  // alphabet is now made again first, also when the font gets empty.
  assert(m_currentIndex >= 0 && m_currentIndex < (int)m_font.size());
  m_font.erase(m_font.begin() + m_currentIndex);

  const int fontSize = static_cast<int>(m_font.size());
  if (m_currentIndex >= fontSize)
    m_currentIndex = 0;
  if (fontSize == 0) {
    m_similarList.clear();
    ui->tableLetters->setRowCount(0);
    updateAlphabet();
    return;
  }

  m_currentLetter = m_font[m_currentIndex];

  updateAlphabet();
  updateView();
}

void
OCRDialog::on_tableAlphabet_cellClicked(int row, int column)
{
  // Get current label
  //B: the cells of the last row after the last letter are empty, and
  // cellClicked() is emitted for them too: a click on one read past the
  // end of m_alphabet (only an assert guarded it), and used what was there
  // as an index in m_font.
  const int alphabetIndex = row * NUM_COLUMNS + column;
  if (row < 0 || column < 0 || column >= NUM_COLUMNS ||
      alphabetIndex >= static_cast<int>(m_alphabet.size())) {
    return;
  }
  const int fontIndex = m_alphabet[alphabetIndex].index;
  if (fontIndex < 0 || fontIndex >= static_cast<int>(m_font.size())) {
    return;
  }
  const QString label = m_font[fontIndex].label;

  // Select the one with the highest confidence
  float best_confidence = -1;
  for (size_t i = 0; i < m_font.size(); ++i) {
    const FontLetter &f = m_font[i];
    
    if (f.label == label && f.confidence > best_confidence) {
      m_currentIndex = (int)i;
      m_currentLetter = m_font[m_currentIndex];
      best_confidence = f.confidence;
    }
  }
  //  and thus the first in tableLetters
  ui->tableLetters->setCurrentCell(0, 0);

  updateView();
}

void
OCRDialog::on_maxSymbol_valueChanged(int arg1)
{
  m_maxNumberOfSymbols = arg1;

  updateView();
}

void
OCRDialog::rebinarizeCurrentLetter()
{
  //B: with no symbol, found or left, the rectangle of the current letter
  // was empty: cv::cvtColor() threw on the empty thumbnail, and nothing
  // caught it in the slot of the "smoothed" box or of the binarization.
  if (m_font.empty() || m_currentLetter.rect.empty()) {
    return;
  }

  // Re-binarize the image of the current symbol
  cv::Mat thumb = Convertor::getCvMat(m_originalImg);
  thumb = thumb(m_currentLetter.rect);
  cv::cvtColor(thumb, thumb, cv::COLOR_BGR2GRAY);

  cv::Mat img_bin(thumb.rows, thumb.cols, CV_8U);

  cv::threshold(
		thumb, img_bin, m_currentLetter.binarization_step, 255, cv::THRESH_BINARY);

  // Holes filling + noise reduction
  if (m_currentLetter.checked)
    cv::medianBlur(img_bin, img_bin, 5);
  m_currentLetter.mask = img_bin;

  updateView();
}

void
OCRDialog::on_smoothed_toggled(bool checked)
{
  m_currentLetter.checked = checked;
  rebinarizeCurrentLetter();
}

/*
void OCRDialog::on_pushButton_3_clicked()
{
  float error1 =0;
  float error2 =0;
  for (const FontLetter &f : m_validatedFont) {
    error1 += std::abs(f.baseline - f.GT_baseline);
    error2 += std::abs(f.baseline2 - f.GT_baseline);
  }

  error1 /= m_validatedFont.size();
  error2 /= m_validatedFont.size();

  //B:useless ???
}
*/

void
OCRDialog::on_binarizationSpinBox_valueChanged(int arg1)
{
  m_currentLetter.binarization_step = arg1;
  rebinarizeCurrentLetter();
}

void
OCRDialog::on_saveFont_clicked()
{
  saveFont();
}

QString
OCRDialog::saveFont()
{
  const QString fontPath = QDir(Core::ConfigurationManager::get(
                                  AppConfigMainGroup, AppConfigFontFolderKey)
                                  .toString())
                             .absolutePath();
  //REM: we open the dialog in the application Font Directory
  // to be able to save the created font with other application fonts
  // and thus be able to use it when batch-generating.

  const QString filters(QStringLiteral("font files (*.bof *.of)"));
  QString filename = QFileDialog::getSaveFileName(
    nullptr, QStringLiteral("Save Font"), fontPath, filters);
  //B: a failed writing only went to the console, and the file name was
  // returned: the caller then read the file, and used the font that was
  // there before, if any, as the one just made
  if (! filename.isEmpty() && ! writeFont(filename)) {
    QMessageBox::critical(this, tr("Save Font"),
                          tr("Unable to write the font to %1.").arg(filename));
    filename.clear();
  }

  return filename;
}

Models::Font *
OCRDialog::getFont() const
{
  auto font = new Models::Font(DEFAULT_FONT_NAME);

  const cv::Mat thumb = Convertor::getCvMat(m_originalImg);

  int sum_spacing_w = 0;
  int sum_spacing_h = 0;
  int nb = 0;

  QHash<QString, std::vector<size_t> > letter2indices;
  const size_t totalNumInstances = m_validatedFont.size();
  for (size_t i=0; i<totalNumInstances; ++i) {
    const FontLetter &fl = m_validatedFont[i];
    letter2indices[fl.label].push_back(i);
  }

  for (auto it = letter2indices.constBegin(); it != letter2indices.constEnd(); ++it) {
    assert(! it.value().empty());
    const size_t ind0 = it.value()[0];
    const FontLetter &fl0 = m_validatedFont[ind0];
    assert(fl0.label == it.key());

    //B:TODO
    // For now, We keep the baseline of the first instance.
    // (It is completely arbitrary)
    // Indeed, currently DocCreator does not handle
    // a different baseline per instance !!!
    // thus we have to choose one...

    const qreal upLine = 0;
    const qreal baseLine = (100.f * fl0.baseline / (float)fl0.rect.height);
    const qreal leftLine = 0;
    const qreal rightLine = 100;

    auto c = new Models::Character(fl0.label,
				   upLine, baseLine, leftLine, rightLine);

    const size_t numInstances = it.value().size();
    for (size_t i=0; i<numInstances; ++i) {
      const FontLetter &fls = m_validatedFont[it.value()[i]];

      const QImage image = getQImageFromMask(thumb(fls.rect), fls.mask);

      auto *cd = new Models::CharacterData(image, (int)i);
      c->add(cd);

      sum_spacing_w += fls.rect.width;
      sum_spacing_h += fls.rect.height;
      ++nb;
    }

    const bool addOk = font->addCharacter(c);
    if (!addOk) {
      qDebug() << "Warning: character for letter " << fl0.label
                << " was not added to font. Already present ?\n";
    }

  }

  if (nb > 0) {
    //add space character to font

    const float mean_spacing_w = static_cast<float>(static_cast<int>(sum_spacing_w / nb + 0.5f));
    const float mean_spacing_h = static_cast<float>(static_cast<int>(sum_spacing_h / nb + 0.5f));

    const qreal upLine = 0;
    const qreal baseLine = 100;
    const qreal leftLine = 0;
    const qreal rightLine = 100;
    auto c = new Models::Character(
      QStringLiteral(" "), upLine, baseLine, leftLine, rightLine);

    QImage image(mean_spacing_w, mean_spacing_h, QImage::Format_ARGB32);
    image.fill(qRgba(255, 255, 255, 0)); //all transparent
    const int picture_id = 0;
    auto *cd = new Models::CharacterData(image, picture_id);
    c->add(cd);
    const bool addOk = font->addCharacter(c);
    if (!addOk) {
      qDebug() << "Warning: character for space letter was not added to font. "
                   "Already present ?\n";
    }
  }

  return font;
}


/*
original code

B: this code is wrong ! It saves the letters present in m_alphabet 
and not the letters added to m_validatedFont.

Models::Font *
OCRDialog::getFont() const
{
  auto font = new Models::Font(DEFAULT_FONT_NAME);

  const cv::Mat thumb = Convertor::getCvMat(m_originalImg);

  int sum_spacing_w = 0;
  int sum_spacing_h = 0;
  int nb = 0;

  const int nbLetters = m_alphabet.size();
  for (int i = 0; i < nbLetters; ++i) {
    const int ind = m_alphabet[i].index;
    const FontLetter &fl = m_font[ind];

    const qreal upLine = 0;
    const qreal baseLine = (100.f * fl.baseline / (float)fl.rect.height);
    const qreal leftLine = 0;
    const qreal rightLine = 100;

    auto c = new Models::Character(fl.label,
				   upLine, baseLine, leftLine, rightLine);
    int picture_id = 0;
    const std::vector<int> sim = getSimilarLetters(fl.label);
    for (int ind2 : sim) {
      const FontLetter &fls = m_font[ind2];

      QImage image = getQImageFromMask(thumb(fls.rect), fls.mask);

      auto *cd = new Models::CharacterData(image, picture_id);
      c->add(cd);

      ++picture_id;

      sum_spacing_w += fls.rect.width;
      sum_spacing_h += fls.rect.height;
      ++nb;
    }

    const bool addOk = font->addCharacter(c);
    if (!addOk) {
      std::cerr << "Warning: character for letter " << fl.label.toStdString()
                << " was not added to font. Already present ?\n";
    }
  }

  if (nb > 0) {
    //add space character to font

    const float mean_spacing_w = static_cast<int>(sum_spacing_w / nb + 0.5f);
    const float mean_spacing_h = static_cast<int>(sum_spacing_h / nb + 0.5f);

    const qreal upLine = 0;
    const qreal baseLine = 100;
    const qreal leftLine = 0;
    const qreal rightLine = 100;
    auto c = new Models::Character(
      QStringLiteral(" "), upLine, baseLine, leftLine, rightLine);

    QImage image(mean_spacing_w, mean_spacing_h, QImage::Format_ARGB32);
    image.fill(qRgba(255, 255, 255, 0)); //all transparent
    const int picture_id = 0;
    auto *cd = new Models::CharacterData(image, picture_id);
    c->add(cd);
    const bool addOk = font->addCharacter(c);
    if (!addOk) {
      std::cerr << "Warning: character for space letter was not added to font. "
                   "Already present ?\n";
    }
  }

  return font;
}
*/

bool
OCRDialog::writeFont(const QString &filename) const
{
  const QString fontName = QFileInfo(filename).completeBaseName();

  Models::Font *font = getFont();
  font->setName(fontName);

  const bool writeOk = IOManager::FontFileManager::writeFont(font, filename);
  if (! writeOk) {
    qDebug()<<"ERROR: unable to write font: "<<filename;
  }

  delete font;

  return writeOk;
}
