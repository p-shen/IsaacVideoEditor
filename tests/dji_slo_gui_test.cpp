#include "dji_slo_recovery.h"
#include "editor_controller.h"
#include "qml_registration.h"
#include "mlt_engine.h"
#include "theme.h"
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class DjiSloGuiTest : public QObject {
    Q_OBJECT
    QQuickWindow *load(QQmlApplicationEngine &engine,EditorController &editor) {
        setEditorQmlContext(engine,editor);engine.load(QUrl::fromLocalFile(QDir::current().filePath("qml/Main.qml")));
        return engine.rootObjects().isEmpty()?nullptr:qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    }
private slots:
    void initTestCase(){qputenv("SDL_AUDIODRIVER","dummy");Media::initializeMlt();QQuickStyle::setStyle("Basic");applyAppTheme(*qobject_cast<QApplication*>(qApp));registerEditorQmlTypes();}
    void menuKeyboardRecoveryImportAndUndo() {
        EditorController editor;QQmlApplicationEngine engine;QSignalSpy warnings(&engine,&QQmlEngine::warnings);auto *window=load(engine,editor);QVERIFY(window);QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *menu=window->findChild<QObject*>("djiSloRecoveryMenuItem");QVERIFY(menu);auto *dialog=window->findChild<QObject*>("djiSloRecoveryDialog");QVERIFY(dialog);
        QVERIFY(QMetaObject::invokeMethod(menu,"triggered"));QTRY_VERIFY(dialog->property("visible").toBool());
        auto *recover=window->findChild<QQuickItem*>("recoverDjiSloButton");QVERIFY(recover);QVERIFY(!recover->isEnabled());
        auto *videos=window->findChild<QQuickItem*>("chooseDjiVideosButton");QVERIFY(videos);videos->forceActiveFocus();QTest::keyClick(window,Qt::Key_Tab);QVERIFY(window->activeFocusItem());QVERIFY(window->activeFocusItem()!=videos);
        QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());
        QTemporaryDir dir;const auto source=dir.filePath("DJI.MP4");QProcess p;p.start("ffmpeg",{"-v","error","-f","lavfi","-i","testsrc2=s=160x96:r=30:d=4","-c:v","libx264","-threads","1",source});QVERIFY(p.waitForFinished());QCOMPARE(p.exitCode(),0);
        QVERIFY(QMetaObject::invokeMethod(menu,"triggered"));dialog->setProperty("videos",QVariantList{QUrl::fromLocalFile(source)});dialog->setProperty("outputFolder",QUrl::fromLocalFile(dir.filePath("out")));window->findChild<QObject*>("djiSloSpeedChoice")->setProperty("currentIndex",1);QTRY_VERIFY(recover->isEnabled());
        auto *job=window->findChild<DjiSloRecovery*>("djiSloRecovery");QVERIFY(job);QSignalSpy done(job,&DjiSloRecovery::finished);QVERIFY(QMetaObject::invokeMethod(recover,"clicked"));QVERIFY(done.wait(20000));QCOMPARE(job->recoveredUrls().size(),1);QVERIFY(!editor.dirty());QCOMPARE(editor.assets().size(),0);
        auto *import=window->findChild<QQuickItem*>("importDjiRecoveredButton");QVERIFY(import);QVERIFY(import->isEnabled());QVERIFY(QMetaObject::invokeMethod(import,"clicked"));QTRY_VERIFY(!editor.loading());QCOMPARE(editor.assets().size(),1);QVERIFY(editor.canUndo());editor.undo();QCOMPARE(editor.assets().size(),0);QVERIFY(QFileInfo::exists(dir.filePath("out/DJI.MP4")));
        QVERIFY(QMetaObject::invokeMethod(dialog,"close"));QVERIFY(QMetaObject::invokeMethod(menu,"triggered"));QCOMPARE(job->recoveredUrls().size(),1);
        const auto output=qEnvironmentVariable("ISAAC_DJI_SCREENSHOTS");
        if(!output.isEmpty()){
            QDir().mkpath(output);
            for(bool dark:{false,true}){setAppColorScheme(*qobject_cast<QApplication*>(qApp),dark?Qt::ColorScheme::Dark:Qt::ColorScheme::Light);QTest::qWait(100);QVERIFY(window->grabWindow().save(output+(dark?"/dji-recovery-dark.png":"/dji-recovery-light.png")));}
        }
        window->resize(760,560);auto font=window->property("font").value<QFont>();font.setPointSize(24);window->setProperty("font",font);recover->forceActiveFocus();QTest::qWait(150);
        auto *scroll=qvariant_cast<QQuickItem*>(dialog->property("contentItem"));QVERIFY(scroll);const auto buttonPosition=recover->mapToScene(QPointF());const auto scrollPosition=scroll->mapToScene(QPointF());
        QVERIFY(buttonPosition.y()>=scrollPosition.y()-1);QVERIFY(buttonPosition.y()+recover->height()<=scrollPosition.y()+scroll->height()+1);
        if(!output.isEmpty())QVERIFY(window->grabWindow().save(output+"/dji-recovery-large-text.png"));
        QCOMPARE(warnings.count(),0);
    }
    void closingActiveDialogCancelsRecovery() {
        EditorController editor;QQmlApplicationEngine engine;auto *window=load(engine,editor);QVERIFY(window);QVERIFY(QTest::qWaitForWindowExposed(window));auto *dialog=window->findChild<QObject*>("djiSloRecoveryDialog");QVERIFY(dialog);auto *job=window->findChild<DjiSloRecovery*>("djiSloRecovery");QVERIFY(job);
        QTemporaryDir dir;const auto source=dir.filePath("DJI.MP4");QFile f(source);QVERIFY(f.open(QIODevice::WriteOnly));f.write("invalid");f.close();QVERIFY(QMetaObject::invokeMethod(dialog,"open"));
        QSignalSpy done(job,&DjiSloRecovery::finished);QVERIFY(job->start({QUrl::fromLocalFile(source)},QUrl::fromLocalFile(dir.filePath("out")),4,{}));QVERIFY(job->running());QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!job->running());QVERIFY(job->status().contains("Canceled"));QVERIFY(job->recoveredUrls().isEmpty());
    }
    void replacingVideoClearsCompanionAudio() {
        EditorController editor;QQmlApplicationEngine engine;auto *window=load(engine,editor);QVERIFY(window);auto *dialog=window->findChild<QObject*>("djiSloRecoveryDialog");QVERIFY(dialog);
        dialog->setProperty("videos",QVariantList{QUrl::fromLocalFile("/tmp/DJI-A.MP4")});dialog->setProperty("audioFile",QUrl::fromLocalFile("/tmp/DJI-A.wav"));QVERIFY(!dialog->property("audioFile").toUrl().isEmpty());
        dialog->setProperty("videos",QVariantList{QUrl::fromLocalFile("/tmp/DJI-B.MP4")});QVERIFY(dialog->property("audioFile").toUrl().isEmpty());
    }
    void autoFolderWorkflowAndSelectionState() {
        EditorController editor;QQmlApplicationEngine engine;QSignalSpy warnings(&engine,&QQmlEngine::warnings);auto *window=load(engine,editor);QVERIFY(window);QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *dialog=window->findChild<QObject*>("djiSloRecoveryDialog");QVERIFY(dialog);auto *speed=window->findChild<QObject*>("djiSloSpeedChoice");QVERIFY(speed);QCOMPARE(speed->property("currentText").toString(),QString("Auto"));
        auto *matching=window->findChild<QQuickItem*>("matchDjiAudioCheck");QVERIFY(matching);QVERIFY(matching->property("checked").toBool());QVERIFY(window->findChild<QQuickItem*>("chooseDjiFolderButton"));
        QTemporaryDir dir;const auto root=dir.filePath("inputs"),out=dir.filePath("out");QVERIFY(QDir().mkpath(root+"/nested"));
        for(const auto &pair:{qMakePair(root+"/one",4),qMakePair(root+"/nested/two",8)}){
            QProcess p;p.start("ffmpeg",{"-v","error","-f","lavfi","-i",QString("testsrc2=s=160x96:r=30:d=%1").arg(pair.second),"-c:v","libx264","-threads","1",pair.first+".MP4"});QVERIFY(p.waitForFinished());QCOMPARE(p.exitCode(),0);
            p.start("ffmpeg",{"-v","error","-f","lavfi","-i","sine=frequency=440:duration=1",pair.first+".wav"});QVERIFY(p.waitForFinished());QCOMPARE(p.exitCode(),0);
        }
        dialog->setProperty("videos",QVariantList{QUrl::fromLocalFile(root+"/one.MP4")});dialog->setProperty("audioFile",QUrl::fromLocalFile(root+"/one.wav"));QVERIFY(!matching->property("checked").toBool());
        dialog->setProperty("sourceFolder",QUrl::fromLocalFile(root));QVERIFY(dialog->property("videos").toList().isEmpty());QVERIFY(dialog->property("audioFile").toUrl().isEmpty());QVERIFY(matching->property("checked").toBool());dialog->setProperty("outputFolder",QUrl::fromLocalFile(out));
        QVERIFY(QMetaObject::invokeMethod(dialog,"open"));auto *recover=window->findChild<QQuickItem*>("recoverDjiSloButton");QVERIFY(recover);QVERIFY(recover->isEnabled());QCOMPARE(recover->property("text").toString(),QString("Recover folder"));
        auto *tool=window->findChild<DjiSloRecovery*>("djiSloRecovery");QVERIFY(tool);QSignalSpy done(tool,&DjiSloRecovery::finished);QVERIFY(QMetaObject::invokeMethod(recover,"clicked"));QVERIFY(done.wait(20000));QCOMPARE(tool->recoveredUrls().size(),2);QVERIFY(QFileInfo::exists(out+"/nested/two.MP4"));QVERIFY(tool->results().join(' ').contains("4×"));QVERIFY(tool->results().join(' ').contains("8×"));QVERIFY(!editor.dirty());
        dialog->setProperty("videos",QVariantList{QUrl::fromLocalFile(root+"/one.MP4")});QVERIFY(dialog->property("sourceFolder").toUrl().isEmpty());QCOMPARE(warnings.count(),0);
    }
};
QTEST_MAIN(DjiSloGuiTest)
#include "dji_slo_gui_test.moc"
