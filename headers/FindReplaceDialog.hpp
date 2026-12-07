#pragma once

#include <QDialog>
#include <QTextDocument>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;

class FindReplaceDialog : public QDialog {
public:
  explicit FindReplaceDialog(QPlainTextEdit &editor, QWidget *parent = nullptr);
  void prepareSearch();

private:
  QTextDocument::FindFlags findFlags() const;
  QTextCursor findFromCursor(const QString &query) const;
  void findNext();
  void replaceCurrent();
  void replaceAll();

  QPlainTextEdit &editor_;
  QLineEdit *query_;
  QLineEdit *replacement_;
  QCheckBox *matchCase_;
  QLabel *message_;
};
