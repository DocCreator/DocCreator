#include "OCRSettingsDialog.hpp"

#include <QBoxLayout>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <cassert>

OCRSettingsDialog::OCRSettingsDialog(QWidget *parent,
                                     const QString &tessdataParentDir)
  : QDialog(parent)
{
  buildGUI();

  //B: TESSDATA_PREFIX, when set, was used even when it gave no language
  // (the tessdata directory itself, as tesseract 4 and 5 take it, gave
  // none), instead of the directory of the configuration
  const QString envDir = qEnvironmentVariable("TESSDATA_PREFIX");
  if (!findTessdataDir(envDir).isEmpty() || tessdataParentDir.isEmpty()) {
    m_dirLE->setText(envDir);
  }
  else {
    m_dirLE->setText(tessdataParentDir);
  }
  //B: an empty directory does not change the text, and OK was left
  // enabled, with no language
  updateLanguages();
}

QString
OCRSettingsDialog::findTessdataDir(const QString &dir)
{
  if (dir.isEmpty()) {
    return QString();
  }
  for (const QString &d : { dir, dir + QStringLiteral("/tessdata") }) {
    const QDir qd(d);
    if (!qd.entryList({ QStringLiteral("*.traineddata") },
                      QDir::Files | QDir::Readable)
           .isEmpty()) {
      return qd.absolutePath();
    }
  }
  return QString();
}

void
OCRSettingsDialog::buildGUI()
{
  auto dirL = new QLabel(tr("tessdata directory"), this);
  dirL->setToolTip(tr("Your \"tessdata\" directory, or its parent directory."));
  m_dirLE = new QLineEdit(this);
  m_dirLE->setReadOnly(true);
  connect(m_dirLE,
          SIGNAL(textChanged(QString)),
          this,
          SLOT(updateLanguages()));

  auto openDirB = new QPushButton(tr("..."), this);
  openDirB->setToolTip(tr("Search for the tessdata directory, or its parent directory"));
  auto getEnvB = new QPushButton(tr("Get env."), this);
  getEnvB->setToolTip(tr("Set directory to TESSDATA_PREFIX environment variable"));

  connect(openDirB, SIGNAL(clicked()), this, SLOT(openDir()));
  connect(getEnvB, SIGNAL(clicked()), this, SLOT(getEnv()));

  auto langL = new QLabel(tr("Language: "), this);
  langL->setToolTip(tr("Choose language to recognize in your document"));
  m_langCB = new QComboBox(this);

  auto buttonBox =
    new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
  m_okButton = buttonBox->button(QDialogButtonBox::Ok);

  auto hLayout = new QHBoxLayout;
  hLayout->addWidget(dirL);
  hLayout->addWidget(m_dirLE);
  hLayout->addWidget(openDirB);
  hLayout->addWidget(getEnvB);
  auto hLayout2 = new QHBoxLayout;
  hLayout2->addWidget(langL);
  hLayout2->addWidget(m_langCB);

  auto vLayout = new QVBoxLayout;
  vLayout->addLayout(hLayout);
  vLayout->addLayout(hLayout2);
  vLayout->addWidget(buttonBox);

  setLayout(vLayout);

  setWindowTitle(tr("Tesseract OCR language settings"));
}

QString
OCRSettingsDialog::tessdataDir() const
{
  return m_tessdataDir;
}

QString
OCRSettingsDialog::language() const
{
  assert(m_langCB);
  return m_langCB->currentText();
}

void
OCRSettingsDialog::openDir()
{
  const QString path =
    QFileDialog::getExistingDirectory(this,
                                      tr("Choose the tessdata directory, or its parent directory"),
                                      QStringLiteral("./"),
                                      QFileDialog::ShowDirsOnly);
  //B: a cancelled dialog cleared the directory
  if (!path.isEmpty()) {
    m_dirLE->setText(path);
  }
}

void
OCRSettingsDialog::getEnv()
{
  m_dirLE->setText(qEnvironmentVariable("TESSDATA_PREFIX"));
}

void
OCRSettingsDialog::updateLanguages()
{
  //populate m_langCB
  m_langCB->clear();

  m_tessdataDir = findTessdataDir(m_dirLE->text());
  if (!m_tessdataDir.isEmpty()) {
    const QStringList files =
      QDir(m_tessdataDir)
        .entryList({ QStringLiteral("*.traineddata") },
                   QDir::Files | QDir::Readable, QDir::Name);
    for (const auto &file : files) {
      QString lang = file;
      lang.truncate(file.lastIndexOf(QStringLiteral(".traineddata")));
      m_langCB->addItem(lang);
    }
  }

  //enable/disable "Ok" button
  const bool enabled = (m_langCB->count() > 0);
  m_okButton->setEnabled(enabled);
}
