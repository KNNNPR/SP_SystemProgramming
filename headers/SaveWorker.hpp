#pragma once

#include <QMutex>
#include <QObject>
#include <QString>

#include <optional>

class SaveWorker : public QObject {
  Q_OBJECT

public:
  bool submitSave(quint64 id, const QString &path, const QString &text);

public slots:
  void processPending();

signals:
  void saveFinished(quint64 id, const QString &text, bool success);

private:
  struct SaveRequest {
    quint64 id;
    QString path;
    QString text;
  };

  std::optional<SaveRequest> takeNext();

  QMutex mutex_;
  std::optional<SaveRequest> pending_;
  bool busy_ = false;
};
