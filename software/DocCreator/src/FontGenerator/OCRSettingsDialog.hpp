#ifndef OCRSETTINGSDIALOG_HPP
#define OCRSETTINGSDIALOG_HPP

#include <QDialog>

class QLineEdit;
class QComboBox;
class QPushButton;

class OCRSettingsDialog : public QDialog
{
  Q_OBJECT

public:
  /*
    The directory of the TESSDATA_PREFIX environment variable is used if it
    has languages, @a tessdataParentDir otherwise. Each can be the tessdata
    directory, as tesseract 4 and 5 take it, or its parent.
   */
  OCRSettingsDialog(QWidget *parent = nullptr,
                    const QString &tessdataParentDir = QString());

  //@return the directory of the .traineddata files, empty if none was found
  QString tessdataDir() const;
  QString language() const;

  /*
    @return the directory of the .traineddata files: @a dir, or its
    "tessdata" subdirectory; empty if neither has any.
  */
  static QString findTessdataDir(const QString &dir);

protected slots:

  void openDir();
  void getEnv();

  void updateLanguages();

protected:
  void buildGUI();

protected:
  QLineEdit *m_dirLE;
  QComboBox *m_langCB;
  QPushButton *m_okButton;
  QString m_tessdataDir;
};

#endif /* !  OCRSETTINGSDIALOG_HPP */
