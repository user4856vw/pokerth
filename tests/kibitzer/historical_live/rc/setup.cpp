#include <QtQuickTest/quicktest.h>
#include <QQmlEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QDebug>
class Setup:public QObject {
 Q_OBJECT
public slots:
 void qmlEngineAvailable(QQmlEngine* engine){
  QQmlComponent c(engine,QUrl::fromLocalFile(QStringLiteral(TEST_DIR "/MockGameTable.qml")));
  auto* mock=c.create();if(!mock)qFatal("Mock GameTable: %s",qPrintable(c.errorString()));
  mock->setParent(engine);
  engine->rootContext()->setContextProperty("GameTable",mock);
 }
};
QUICK_TEST_MAIN_WITH_SETUP(historical_ui,Setup)
#include "setup.moc"
