#include "EditorWindow.hpp"
#include "FindReplaceDialog.hpp"
#include "SaveWorker.hpp"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QColorDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontDialog>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPalette>
#include <QPrintDialog>
#include <QPrinter>
#include <QStatusBar>
#include <QStringDecoder>
#include <QTextDocument>

namespace {
constexpr int autoSaveIntervalMs = 5'000;

QString normalizedPath(const QString &path) {
  const QFileInfo file(path);
  const QString canonical = file.canonicalFilePath();
  if (!canonical.isEmpty()) {
    return canonical;
  }

  const QString directory = QFileInfo(file.absolutePath()).canonicalFilePath();
  if (!directory.isEmpty()) {
    return QDir(directory).filePath(file.fileName());
  }
  return QDir::cleanPath(file.absoluteFilePath());
}
} // namespace

EditorWindow::EditorWindow() : editor_(this), saveWorker_(new SaveWorker) {
  setCentralWidget(&editor_);
  editor_.setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  editor_.document()->setDocumentMargin(12);
  editor_.document()->setModified(false);
  resize(880, 620);
  updateTitle(false);
  createMenus();
  statusBar()->showMessage(tr("Ready"));

  connect(&editor_, &QPlainTextEdit::modificationChanged, this,
          &EditorWindow::updateTitle);

  saveWorker_->moveToThread(&saveThread_);

  connect(this, &EditorWindow::saveWorkAvailable, saveWorker_,
          &SaveWorker::processPending, Qt::QueuedConnection);
  connect(saveWorker_, &SaveWorker::saveFinished, this,
          &EditorWindow::onSaveFinished, Qt::QueuedConnection);
  connect(&saveThread_, &QThread::finished, saveWorker_, &QObject::deleteLater);

  saveThread_.start();

  connect(&autoSaveTimer_, &QTimer::timeout, this, &EditorWindow::autoSave);
  autoSaveTimer_.start(autoSaveIntervalMs);
}

EditorWindow::~EditorWindow() {
  autoSaveTimer_.stop();
  saveThread_.quit();
  saveThread_.wait();
}

void EditorWindow::createMenus() {
  auto *file = menuBar()->addMenu(tr("&File"));
  file->addAction(tr("&New Window"), QKeySequence::New, this,
                  &EditorWindow::openNewWindow);
  file->addAction(tr("&Open…"), QKeySequence::Open, this,
                  &EditorWindow::openFile);
  file->addSeparator();
  file->addAction(tr("&Save"), QKeySequence::Save, this,
                  &EditorWindow::startSave);
  saveAsAction_ = file->addAction(tr("Save &As…"), QKeySequence::SaveAs, this,
                                  &EditorWindow::saveAs);
  file->addSeparator();
  file->addAction(tr("&Print…"), QKeySequence::Print, this,
                  &EditorWindow::printDocument);
  file->addSeparator();
  file->addAction(tr("&Close Window"), QKeySequence::Close, this,
                  &QWidget::close);

  auto *edit = menuBar()->addMenu(tr("&Edit"));
  auto *undo = edit->addAction(tr("&Undo"), QKeySequence::Undo, &editor_,
                               &QPlainTextEdit::undo);
  auto *redo = edit->addAction(tr("&Redo"), QKeySequence::Redo, &editor_,
                               &QPlainTextEdit::redo);
  undo->setEnabled(false);
  redo->setEnabled(false);
  connect(&editor_, &QPlainTextEdit::undoAvailable, undo, &QAction::setEnabled);
  connect(&editor_, &QPlainTextEdit::redoAvailable, redo, &QAction::setEnabled);

  edit->addSeparator();
  auto *cut = edit->addAction(tr("Cu&t"), QKeySequence::Cut, &editor_,
                              &QPlainTextEdit::cut);
  auto *copy = edit->addAction(tr("&Copy"), QKeySequence::Copy, &editor_,
                               &QPlainTextEdit::copy);
  cut->setEnabled(false);
  copy->setEnabled(false);
  connect(&editor_, &QPlainTextEdit::copyAvailable, cut, &QAction::setEnabled);
  connect(&editor_, &QPlainTextEdit::copyAvailable, copy, &QAction::setEnabled);
  edit->addAction(tr("&Paste"), QKeySequence::Paste, &editor_,
                  &QPlainTextEdit::paste);
  edit->addAction(tr("Select &All"), QKeySequence::SelectAll, &editor_,
                  &QPlainTextEdit::selectAll);

  edit->addSeparator();
  auto *find = edit->addAction(tr("&Find and Replace…"), this,
                               &EditorWindow::showFindReplace);
  find->setShortcuts(
      {QKeySequence::Find, QKeySequence(QStringLiteral("Ctrl+H"))});

  auto *view = menuBar()->addMenu(tr("&View"));
  view->addAction(tr("&Font…"), this, &EditorWindow::chooseFont);
  view->addAction(tr("Text &Color…"), this, &EditorWindow::chooseTextColor);
}

void EditorWindow::openNewWindow() {
  auto *window = new EditorWindow;
  window->setAttribute(Qt::WA_DeleteOnClose);
  window->show();
}

EditorWindow *EditorWindow::otherWindowForPath(const QString &path) const {
  for (QWidget *widget : QApplication::topLevelWidgets()) {
    auto *window = qobject_cast<EditorWindow *>(widget);
    if (window && window != this &&
        (window->currentPath_ == path || window->savingPath_ == path)) {
      return window;
    }
  }
  return nullptr;
}

void EditorWindow::openFile() {
  const QString selected = QFileDialog::getOpenFileName(
      this, tr("Open Text File"), {}, tr("Text Files (*.txt);;All Files (*)"));
  if (selected.isEmpty()) {
    return;
  }

  const QString path = normalizedPath(selected);
  EditorWindow *existing = path == currentPath_ || path == savingPath_
                               ? this
                               : otherWindowForPath(path);
  if (existing) {
    if (existing->isMinimized()) {
      existing->showNormal();
    }
    existing->raise();
    existing->activateWindow();
    return;
  }

  if (currentPath_.isEmpty() && savingPath_.isEmpty() &&
      !editor_.document()->isModified()) {
    loadFile(path);
    return;
  }

  auto *window = new EditorWindow;
  if (!window->loadFile(path)) {
    delete window;
    return;
  }
  window->setAttribute(Qt::WA_DeleteOnClose);
  window->show();
}

bool EditorWindow::loadFile(const QString &path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    QMessageBox::warning(this, tr("Could Not Open File"),
                         tr("Check that you can read this file: %1")
                             .arg(QDir::toNativeSeparators(path)));
    return false;
  }

  const QByteArray data = file.readAll();
  if (file.error() != QFileDevice::NoError) {
    QMessageBox::warning(this, tr("Could Not Read File"),
                         tr("Could not read the entire file: %1")
                             .arg(QDir::toNativeSeparators(path)));
    return false;
  }

  QStringDecoder decoder(QStringDecoder::Utf8,
                         QStringConverter::Flag::Stateless);
  const QString text = decoder(data);
  if (decoder.hasError()) {
    QMessageBox::warning(this, tr("Could Not Open File"),
                         tr("The file must contain UTF-8 text."));
    return false;
  }

  currentPath_ = path;
  editor_.setPlainText(text);
  editor_.document()->setModified(false);
  updateTitle(false);
  statusBar()->showMessage(tr("File opened"), 3000);
  return true;
}

void EditorWindow::closeEvent(QCloseEvent *event) {
  if (!savingPath_.isEmpty()) {
    statusBar()->showMessage(
        tr("Saving in progress. Try closing after it finishes."));
    event->ignore();
    return;
  }

  if (editor_.document()->isModified()) {
    const auto answer = QMessageBox::warning(
        this, tr("Unsaved Changes"), tr("Save changes before closing?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);
    if (answer != QMessageBox::Discard) {
      event->ignore();
      if (answer == QMessageBox::Save) {
        closeAfterSave_ = true;
        startSave();
        if (savingPath_.isEmpty()) {
          closeAfterSave_ = false;
        }
      }
      return;
    }
  }

  autoSaveTimer_.stop();
  QMainWindow::closeEvent(event);
}

void EditorWindow::updateTitle(bool modified) {
  const QString name = currentPath_.isEmpty()
                           ? tr("Untitled")
                           : QFileInfo(currentPath_).fileName();
  setWindowTitle(tr("%1%2 — TextEditor")
                     .arg(name, modified ? QStringLiteral("*") : QString()));
}

void EditorWindow::startSave() {
  const QString path = savingPath_.isEmpty() ? currentPath_ : savingPath_;
  if (path.isEmpty()) {
    saveAs();
    return;
  }

  beginSave(path);
}

void EditorWindow::saveAs() {
  if (!savingPath_.isEmpty()) {
    return;
  }

  const QString suggested =
      currentPath_.isEmpty() ? QStringLiteral("document.txt") : currentPath_;
  const QString selected =
      QFileDialog::getSaveFileName(this, tr("Save Text File"), suggested,
                                   tr("Text Files (*.txt);;All Files (*)"));
  if (selected.isEmpty()) {
    return;
  }

  const QString path = normalizedPath(selected);
  if (otherWindowForPath(path)) {
    QMessageBox::warning(
        this, tr("File in Use"),
        tr("Another window has this file open or is saving it."));
    return;
  }
  beginSave(path);
}

void EditorWindow::autoSave() {
  if (!savingPath_.isEmpty() || currentPath_.isEmpty() ||
      !editor_.document()->isModified() || QApplication::activeModalWidget()) {
    return;
  }
  beginSave(currentPath_);
}

void EditorWindow::beginSave(const QString &path) {
  savingPath_ = path;
  saveAsAction_->setEnabled(false);
  const QString text = editor_.toPlainText();
  const quint64 requestId = ++latestSaveId_;

  if (saveWorker_->submitSave(requestId, savingPath_, text)) {
    statusBar()->showMessage(tr("Saving…"));
    emit saveWorkAvailable();
  } else {
    statusBar()->showMessage(tr("Saving… Latest snapshot queued."));
  }
}

void EditorWindow::onSaveFinished(quint64 requestId, const QString &text,
                                  bool success) {
  if (success) {
    currentPath_ = savingPath_;
    editor_.document()->setModified(editor_.toPlainText() != text);
    updateTitle(editor_.document()->isModified());
  }

  if (requestId != latestSaveId_) {
    return;
  }

  const bool shouldClose =
      closeAfterSave_ && success && !editor_.document()->isModified();
  const bool wasClosing = closeAfterSave_;
  closeAfterSave_ = false;
  const QString savedPath = savingPath_;
  savingPath_.clear();
  saveAsAction_->setEnabled(true);

  if (success) {
    statusBar()->showMessage(tr("Saved"), 3000);
  } else {
    const QString message =
        tr("Could not save %1.").arg(QDir::toNativeSeparators(savedPath));
    statusBar()->showMessage(message, 5000);
    if (wasClosing) {
      QMessageBox::warning(this, tr("Save Failed"), message);
    }
  }

  if (shouldClose) {
    QTimer::singleShot(0, this, &QWidget::close);
  }
}

void EditorWindow::showFindReplace() {
  if (!findDialog_) {
    findDialog_ = new FindReplaceDialog(editor_, this);
  }
  findDialog_->show();
  findDialog_->raise();
  findDialog_->activateWindow();
  findDialog_->prepareSearch();
}

void EditorWindow::chooseFont() {
  bool accepted = false;
  const QFont font =
      QFontDialog::getFont(&accepted, editor_.font(), this, tr("Editor Font"));
  if (accepted) {
    const bool modified = editor_.document()->isModified();
    editor_.setFont(font);
    editor_.document()->setModified(modified);
  }
}

void EditorWindow::chooseTextColor() {
  QPalette palette = editor_.palette();
  const QColor color = QColorDialog::getColor(palette.color(QPalette::Text),
                                              this, tr("Text Color"));
  if (color.isValid()) {
    palette.setColor(QPalette::Text, color);
    editor_.setPalette(palette);
  }
}

void EditorWindow::printDocument() {
  QPrinter printer(QPrinter::HighResolution);
  printer.setDocName(currentPath_.isEmpty()
                         ? tr("Untitled")
                         : QFileInfo(currentPath_).fileName());

  QPrintDialog dialog(&printer, this);
  dialog.setWindowTitle(tr("Print"));
  if (editor_.textCursor().hasSelection()) {
    dialog.setOption(QAbstractPrintDialog::PrintSelection);
  }
  if (dialog.exec() == QDialog::Accepted) {
    editor_.print(&printer);
  }
}
