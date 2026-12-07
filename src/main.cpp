#include "EditorWindow.hpp"

#include <QApplication>

int main(int argc, char *argv[]) {
  QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
  QApplication app(argc, argv);
  auto *window = new EditorWindow;
  window->setAttribute(Qt::WA_DeleteOnClose);
  window->show();
  return app.exec();
}
