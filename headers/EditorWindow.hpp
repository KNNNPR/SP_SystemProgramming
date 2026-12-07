#pragma once

#include <QMainWindow>
#include <QPlainTextEdit>
#include <QString>
#include <QThread>
#include <QTimer>

class QAction;
class FindReplaceDialog;
class QCloseEvent;
class SaveWorker;

class EditorWindow : public QMainWindow {
  Q_OBJECT

public:
  EditorWindow();
  ~EditorWindow() override;

signals:
  void saveWorkAvailable();

protected:
  void closeEvent(QCloseEvent *event) override;

private:
  void createMenus();
  void openNewWindow();
  void openFile();
  bool loadFile(const QString &path);
  EditorWindow *otherWindowForPath(const QString &path) const;
  void startSave();
  void saveAs();
  void autoSave();
  void beginSave(const QString &path);
  void onSaveFinished(quint64 requestId, const QString &text, bool success);
  void updateTitle(bool modified);
  void showFindReplace();
  void chooseFont();
  void chooseTextColor();
  void printDocument();

  QPlainTextEdit editor_;
  QAction *saveAsAction_ = nullptr;
  FindReplaceDialog *findDialog_ = nullptr;
  QString currentPath_;
  QString savingPath_;
  quint64 latestSaveId_ = 0;
  bool closeAfterSave_ = false;
  SaveWorker *saveWorker_;
  QThread saveThread_;
  QTimer autoSaveTimer_;
};
