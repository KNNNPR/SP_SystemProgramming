#include "FindReplaceDialog.hpp"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextCursor>
#include <QVBoxLayout>

FindReplaceDialog::FindReplaceDialog(QPlainTextEdit &editor, QWidget *parent)
    : QDialog(parent), editor_(editor), query_(new QLineEdit(this)),
      replacement_(new QLineEdit(this)),
      matchCase_(new QCheckBox(tr("Match case"), this)),
      message_(new QLabel(this)) {
  setWindowTitle(tr("Find and Replace"));
  setMinimumWidth(420);

  auto *fields = new QFormLayout;
  fields->addRow(tr("&Find:"), query_);
  fields->addRow(tr("&Replace with:"), replacement_);
  fields->addRow(matchCase_);

  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
  auto *find =
      buttons->addButton(tr("Find Next"), QDialogButtonBox::ActionRole);
  auto *replace =
      buttons->addButton(tr("Replace"), QDialogButtonBox::ActionRole);
  auto *replaceAllButton =
      buttons->addButton(tr("Replace All"), QDialogButtonBox::ActionRole);
  find->setDefault(true);

  auto *layout = new QVBoxLayout(this);
  layout->addLayout(fields);
  layout->addWidget(message_);
  layout->addWidget(buttons);

  connect(find, &QPushButton::clicked, this, &FindReplaceDialog::findNext);
  connect(replace, &QPushButton::clicked, this,
          &FindReplaceDialog::replaceCurrent);
  connect(replaceAllButton, &QPushButton::clicked, this,
          &FindReplaceDialog::replaceAll);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
  connect(query_, &QLineEdit::textChanged, message_, &QLabel::clear);
}

void FindReplaceDialog::prepareSearch() {
  const QString selection = editor_.textCursor().selectedText();
  if (!selection.isEmpty() && !selection.contains(QChar::ParagraphSeparator)) {
    query_->setText(selection);
  }
  message_->clear();
  query_->setFocus();
  query_->selectAll();
}

QTextDocument::FindFlags FindReplaceDialog::findFlags() const {
  if (matchCase_->isChecked()) {
    return QTextDocument::FindCaseSensitively;
  }
  return {};
}

QTextCursor FindReplaceDialog::findFromCursor(const QString &query) const {
  QTextDocument *document = editor_.document();
  QTextCursor match = document->find(query, editor_.textCursor(), findFlags());
  if (match.isNull()) {
    match = document->find(query, 0, findFlags());
  }
  return match;
}

void FindReplaceDialog::findNext() {
  const QString query = query_->text();
  if (query.isEmpty()) {
    message_->setText(tr("Enter text to find."));
    return;
  }

  const QTextCursor match = findFromCursor(query);
  if (match.isNull()) {
    message_->setText(tr("No matches found."));
    return;
  }

  editor_.setTextCursor(match);
  editor_.ensureCursorVisible();
  message_->setText(tr("Match selected."));
}

void FindReplaceDialog::replaceCurrent() {
  const QString query = query_->text();
  if (query.isEmpty()) {
    message_->setText(tr("Enter text to find."));
    return;
  }

  QTextCursor match = editor_.textCursor();
  const auto sensitivity =
      matchCase_->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
  if (!match.hasSelection() ||
      match.selectedText().compare(query, sensitivity) != 0) {
    match = findFromCursor(query);
  }
  if (match.isNull()) {
    message_->setText(tr("No matches found."));
    return;
  }

  match.insertText(replacement_->text());
  editor_.setTextCursor(match);
  editor_.ensureCursorVisible();
  message_->setText(tr("Match replaced."));
}

void FindReplaceDialog::replaceAll() {
  const QString query = query_->text();
  if (query.isEmpty()) {
    message_->setText(tr("Enter text to find."));
    return;
  }

  QTextDocument *document = editor_.document();
  QTextCursor match = document->find(query, 0, findFlags());
  if (match.isNull()) {
    message_->setText(tr("No matches found."));
    return;
  }

  const QString replacement = replacement_->text();
  const auto flags = findFlags();
  int count = 0;
  QTextCursor undoGroup(document);
  undoGroup.beginEditBlock();
  while (!match.isNull()) {
    match.insertText(replacement);
    ++count;
    match = document->find(query, match, flags);
  }
  undoGroup.endEditBlock();

  message_->setText(tr("Replaced %1 matches.").arg(count));
}
