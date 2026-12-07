#include "SaveWorker.hpp"

#include <QByteArray>
#include <QMutexLocker>
#include <QSaveFile>

static bool writeSnapshot(const QString &path, const QByteArray &data) {
  QSaveFile snapshotFile(path);
  if (!snapshotFile.open(QIODevice::WriteOnly)) {
    return false;
  }
  if (data.size() != snapshotFile.write(data)) {
    return false;
  }
  if (!snapshotFile.commit()) {
    return false;
  }
  return true;
}

bool SaveWorker::submitSave(quint64 id, const QString &path, const QString &text) {
  QMutexLocker lock(&mutex_);
  pending_ = SaveRequest{id, path, text};

  if (busy_) {
    return false;
  }

  busy_ = true;
  return true;
}

std::optional<SaveWorker::SaveRequest> SaveWorker::takeNext() {
  QMutexLocker lock(&mutex_);
  if (!pending_) {
    busy_ = false;
    return std::nullopt;
  }

  auto request = pending_;
  pending_.reset();
  return request;
}

void SaveWorker::processPending() {
  while (auto request = takeNext()) {
    const bool success = writeSnapshot(request->path, request->text.toUtf8());
    emit saveFinished(request->id, request->text, success);
  }
}
