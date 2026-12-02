#include "dji_slo_recovery.h"
#include <QApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QThread>
#include <QScopeGuard>
#include <QtEndian>
#include <QtTest>
#include <cstdio>

class DjiSloRecoveryTest : public QObject {
    Q_OBJECT
    static QByteArray run(const QString &program,const QStringList &args) {
        QProcess p;p.start(program,args);
        if(!p.waitForFinished(30000)||p.exitCode()!=0) { qWarning()<<p.readAllStandardError();return {}; }
        return p.readAllStandardOutput();
    }
    static QByteArray read(const QString &path) {QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray{};}
    static void put(const QString &path,const QByteArray &data) {QFile f(path);QVERIFY(f.open(QIODevice::WriteOnly));QCOMPARE(f.write(data),data.size());}
    static QVariantList urls(const QStringList &paths) {QVariantList result;for(const auto &path:paths)result.append(QUrl::fromLocalFile(path));return result;}
    static QJsonObject video(const QString &path) {return QJsonDocument::fromJson(run("ffprobe",{"-v","error","-select_streams","v:0","-show_streams","-of","json",path})).object()["streams"].toArray().first().toObject();}
    static QByteArray packets(const QString &path) {return run("ffprobe",{"-v","error","-select_streams","v:0","-show_packets","-show_entries","packet=data_hash","-show_data_hash","sha256","-of","compact",path});}
    static void makeVideo(const QString &path,const QString &codec="libx264",int seconds=4) {
        QProcess p;QStringList args{"-v","error","-f","lavfi","-i",QString("testsrc2=s=160x96:r=30:d=%1").arg(seconds),"-c:v",codec,"-threads","1"};
        if(codec=="libx265")args<<"-x265-params"<<"pools=none:frame-threads=1:log-level=error";
        args<<"-pix_fmt"<<"yuv420p"<<"-colorspace"<<"bt709"<<"-color_primaries"<<"bt709"<<"-color_trc"<<"bt709"<<path;
        p.start("ffmpeg",args);QVERIFY(p.waitForFinished(30000));QVERIFY2(p.exitCode()==0,p.readAllStandardError().constData());
    }
    static void makeAudio(const QString &path,double seconds=1) {
        QProcess p;p.start("ffmpeg",{"-v","error","-f","lavfi","-i",QString("sine=frequency=440:duration=%1").arg(seconds),path});QVERIFY(p.waitForFinished());QVERIFY2(p.exitCode()==0,p.readAllStandardError().constData());
    }
    static bool finish(DjiSloRecovery &job,QSignalSpy &done) {const bool finished=done.count()>0||done.wait(20000);if(job.recoveredUrls().isEmpty())qInfo()<<job.status()<<job.results();return finished;}
private slots:
    void automaticSpeed_data() {
        QTest::addColumn<int>("seconds");QTest::addColumn<double>("audioSeconds");QTest::addColumn<int>("expected");
        QTest::newRow("4x")<<4<<1.0<<4;QTest::newRow("8x")<<8<<1.0<<8;
        QTest::newRow("short-padded-audio")<<3<<.4<<8;QTest::newRow("both-fit")<<1<<.2<<0;
        QTest::newRow("neither-fits")<<4<<3.0<<0;QTest::newRow("missing-audio")<<4<<0.0<<0;
        QTest::newRow("250ms-boundary")<<4<<1.25<<4;
    }
    void automaticSpeed() {
        QFETCH(int,seconds);QFETCH(double,audioSeconds);QFETCH(int,expected);QTemporaryDir dir;const auto source=dir.filePath("DJI.MP4"),audio=dir.filePath("selected.wav");makeVideo(source,"libx264",seconds);if(audioSeconds>0)makeAudio(audio,audioSeconds);
        DjiSloRecovery job;QSignalSpy done(&job,&DjiSloRecovery::finished);QVERIFY(job.start(urls({source}),QUrl::fromLocalFile(dir.filePath("out")),0,audioSeconds>0?QUrl::fromLocalFile(audio):QUrl()));QVERIFY(finish(job,done));
        QCOMPARE(job.recoveredUrls().size(),expected?1:0);
        if(expected){const auto stream=video(job.recoveredUrls().first().toUrl().toLocalFile());QVERIFY(qAbs(stream["duration"].toString().toDouble()-double(seconds)/expected)<.02);QVERIFY(job.results().join(' ').contains(QString::number(expected)+"×"));}
        else QVERIFY(job.results().join(' ').contains("Needs review"));
    }
    void folderPairsMixedSpeedsAndPreservesSubfolders() {
        QTemporaryDir dir;const auto root=dir.filePath("source"),out=root+"/recovered";QVERIFY(QDir().mkpath(root+"/day1"));QVERIFY(QDir().mkpath(root+"/day2"));QVERIFY(QDir().mkpath(out));
        makeVideo(root+"/day1/clip.MP4");makeAudio(root+"/day1/CLIP.wav");makeVideo(root+"/day2/clip.MP4","libx264",8);makeAudio(root+"/day2/clip.WAV");
        QVERIFY(QFile::copy(root+"/day1/clip.MP4",root+"/missing.MP4"));QVERIFY(QFile::copy(root+"/day1/clip.MP4",root+"/multiple.MP4"));makeAudio(root+"/multiple.wav");makeAudio(root+"/multiple.aac");
        put(out+"/excluded.MP4","KEEP");
#ifdef Q_OS_UNIX
        QVERIFY(QFile::link(root+"/day1/clip.MP4",root+"/linked.MP4"));QVERIFY(QFile::link(root+"/day1",root+"/linked-folder"));
#endif
        DjiSloRecovery job;QSignalSpy done(&job,&DjiSloRecovery::finished);QVERIFY(job.startFolder(QUrl::fromLocalFile(root),QUrl::fromLocalFile(out),0));QVERIFY(finish(job,done));
        QCOMPARE(job.recoveredUrls().size(),2);QCOMPARE(job.results().size(),4);QVERIFY(QFileInfo::exists(out+"/day1/clip.MP4"));QVERIFY(QFileInfo::exists(out+"/day2/clip.MP4"));QCOMPARE(read(out+"/excluded.MP4"),QByteArray("KEEP"));
        for(const auto &sub:{"day1","day2"}){const auto output=out+"/"+sub+"/clip.MP4";QVERIFY(qAbs(video(output)["duration"].toString().toDouble()-1)<.02);QCOMPARE(packets(output),packets(root+"/"+sub+"/clip.MP4"));}
        const auto messages=job.results().join('\n');QVERIFY(messages.contains("day1/clip.MP4"));QVERIFY(messages.contains("4×"));QVERIFY(messages.contains("8×"));QVERIFY(messages.contains("missing.MP4 — Needs review"));QVERIFY(messages.contains("multiple.MP4 — Needs review"));
        QVERIFY(!job.startFolder(QUrl::fromLocalFile(root),QUrl::fromLocalFile(root),0));
    }
    void selectedBatchAutoMatchesAndManualVideoOnlyStillWorks() {
        QTemporaryDir dir;const auto source=dir.filePath("DJI.MP4");makeVideo(source);makeAudio(dir.filePath("dji.aac"));DjiSloRecovery job;QSignalSpy done(&job,&DjiSloRecovery::finished);
        QVERIFY(job.start(urls({source}),QUrl::fromLocalFile(dir.filePath("auto")),0,{},true));QVERIFY(finish(job,done));QCOMPARE(job.recoveredUrls().size(),1);
        makeAudio(dir.filePath("DJI.wav"),3);done.clear();QVERIFY(job.startFolder(QUrl::fromLocalFile(dir.path()),QUrl::fromLocalFile(dir.filePath("manual")),4,false));QVERIFY(finish(job,done));
        QVERIFY(QFileInfo::exists(dir.filePath("manual/DJI.MP4")));const auto probe=QJsonDocument::fromJson(run("ffprobe",{"-v","error","-show_streams","-of","json",dir.filePath("manual/DJI.MP4")})).object();QCOMPARE(probe["streams"].toArray().size(),1);
    }
    void folderCancellationRestartAndEmptySelection() {
        QTemporaryDir dir;const auto root=dir.filePath("source");QVERIFY(QDir().mkpath(root));DjiSloRecovery job;QSignalSpy done(&job,&DjiSloRecovery::finished);
        QVERIFY(job.startFolder(QUrl::fromLocalFile(root),QUrl::fromLocalFile(dir.filePath("empty-out")),0));QVERIFY(finish(job,done));QVERIFY(job.status().contains("No MP4"));
        makeVideo(root+"/DJI.MP4");done.clear();QVERIFY(job.startFolder(QUrl::fromLocalFile(root),QUrl::fromLocalFile(dir.filePath("cancel-out")),4,false));job.cancel();QVERIFY(!job.running());QVERIFY(job.status().contains("Canceled"));
        done.clear();QVERIFY(job.start(urls({root+"/DJI.MP4"}),QUrl::fromLocalFile(dir.filePath("restart-out")),4,{}));QVERIFY(finish(job,done));QCOMPARE(job.recoveredUrls().size(),1);QCOMPARE(done.count(),1);
        QVERIFY(!QFileInfo::exists(dir.filePath("cancel-out/DJI.MP4")));
    }
    void rejectsAncestorOutputAndEscapingOutputSubfolder() {
        QTemporaryDir dir;const auto root=dir.filePath("inputs"),out=dir.filePath("out"),outside=dir.filePath("outside");QVERIFY(QDir().mkpath(root+"/day"));QVERIFY(QDir().mkpath(out));QVERIFY(QDir().mkpath(outside));makeVideo(root+"/day/DJI.MP4");makeAudio(root+"/day/DJI.wav");
        DjiSloRecovery job;QVERIFY(!job.startFolder(QUrl::fromLocalFile(root),QUrl::fromLocalFile(dir.path()),0));QVERIFY(job.status().contains("contains the source",Qt::CaseInsensitive));
#ifdef Q_OS_UNIX
        QVERIFY(QFile::link(outside,out+"/day"));QSignalSpy done(&job,&DjiSloRecovery::finished);QVERIFY(job.startFolder(QUrl::fromLocalFile(root),QUrl::fromLocalFile(out),0));QVERIFY(finish(job,done));QVERIFY(job.recoveredUrls().isEmpty());QVERIFY(!QFileInfo::exists(outside+"/DJI.MP4"));QVERIFY(job.results().join(' ').contains("outside the output"));
#endif
    }
    void losslessCorrection_data() {QTest::addColumn<QString>("codec");QTest::addColumn<int>("speed");QTest::newRow("h264-4x")<<QString("libx264")<<4;QTest::newRow("hevc-8x")<<QString("libx265")<<8;}
    void losslessCorrection() {
        QFETCH(QString,codec);QFETCH(int,speed);QTemporaryDir dir;const auto plain=dir.filePath("plain.mp4"),source=dir.filePath("DJI 空格 clip.MP4");makeVideo(plain,codec,speed);
        QProcess rotation;rotation.start("ffmpeg",{"-v","error","-display_rotation:v:0","90","-i",plain,"-c","copy",source});QVERIFY(rotation.waitForFinished());QCOMPARE(rotation.exitCode(),0);
        const auto original=read(source);const auto before=video(source);QVERIFY(!before["side_data_list"].toArray().isEmpty());DjiSloRecovery job;QSignalSpy done(&job,&DjiSloRecovery::finished);
        QVERIFY(job.start(urls({source}),QUrl::fromLocalFile(dir.filePath("recovered")),speed,{}));QVERIFY(finish(job,done));QVERIFY(!job.running());
        QCOMPARE(job.recoveredUrls().size(),1);const auto output=job.recoveredUrls().first().toUrl().toLocalFile();const auto after=video(output);
        QCOMPARE(read(source),original);QCOMPARE(packets(output),packets(source));QCOMPARE(after["codec_name"],before["codec_name"]);QCOMPARE(after["nb_frames"],before["nb_frames"]);
        for(const auto &key:{"width","height","pix_fmt","color_space","color_primaries","color_transfer","side_data_list"})QCOMPARE(after[key],before[key]);
        QVERIFY(qAbs(after["duration"].toString().toDouble()-1)<.02);QCOMPARE(after["avg_frame_rate"].toString(),QString::number(30*speed)+"/1");QCOMPARE(job.progress(),1.0);
        // A successful copy must also decode in presentation order after the remux.
        QVERIFY(!run("ffmpeg",{"-v","error","-i",output,"-map","0:v:0","-f","framemd5","-"}).isEmpty());
    }
    void companionAudioAndMismatch() {
        QTemporaryDir dir;const auto source=dir.filePath("DJI.MP4"),audio=dir.filePath("sound.wav"),wrong=dir.filePath("wrong.wav");makeVideo(source);
        for(const auto &pair:{qMakePair(audio,1),qMakePair(wrong,2)}){QProcess p;p.start("ffmpeg",{"-v","error","-f","lavfi","-i",QString("sine=frequency=440:duration=%1").arg(pair.second),pair.first});QVERIFY(p.waitForFinished());QCOMPARE(p.exitCode(),0);}
        DjiSloRecovery job;QSignalSpy done(&job,&DjiSloRecovery::finished);QVERIFY(job.start(urls({source}),QUrl::fromLocalFile(dir.filePath("good")),4,QUrl::fromLocalFile(audio)));QVERIFY(finish(job,done));QCOMPARE(job.recoveredUrls().size(),1);
        const auto output=job.recoveredUrls().first().toUrl().toLocalFile();const auto streams=QJsonDocument::fromJson(run("ffprobe",{"-v","error","-show_streams","-of","json",output})).object()["streams"].toArray();QCOMPARE(streams.size(),2);QCOMPARE(streams[1].toObject()["codec_name"].toString(),QString("aac"));QVERIFY(qAbs(streams[1].toObject()["duration"].toString().toDouble()-1)<.05);
        const auto pcm=run("ffmpeg",{"-v","error","-i",output,"-map","0:a:0","-f","s16le","-ac","1","-ar","8000","-"});int crossings=0;for(int i=2;i+1<pcm.size();i+=2)if(qFromLittleEndian<qint16>(pcm.constData()+i)>=0&&qFromLittleEndian<qint16>(pcm.constData()+i-2)<0)++crossings;QVERIFY(qAbs(crossings-440)<20);
        done.clear();QVERIFY(job.start(urls({source}),QUrl::fromLocalFile(dir.filePath("bad")),4,QUrl::fromLocalFile(wrong)));QVERIFY(finish(job,done));QVERIFY(job.recoveredUrls().isEmpty());QVERIFY(job.results().join(' ').contains("audio",Qt::CaseInsensitive));QVERIFY(!QFileInfo::exists(dir.filePath("bad/DJI.MP4")));
        QVERIFY(!job.start(urls({source,source}),QUrl::fromLocalFile(dir.filePath("batch")),4,QUrl::fromLocalFile(audio)));
    }
    void protectsDestinationsAndContinuesBatch() {
        QTemporaryDir dir;const auto source=dir.filePath("DJI.MP4"),second=dir.filePath("other.MP4");makeVideo(source);QVERIFY(QFile::copy(source,second));const auto out=dir.filePath("out");QVERIFY(QDir().mkpath(out));put(out+"/DJI.MP4","KEEP");
        DjiSloRecovery job;QSignalSpy done(&job,&DjiSloRecovery::finished);QVERIFY(job.start(urls({source,second}),QUrl::fromLocalFile(out),4,{}));QVERIFY(finish(job,done));QCOMPARE(read(out+"/DJI.MP4"),QByteArray("KEEP"));QCOMPARE(job.recoveredUrls().size(),1);QCOMPARE(job.results().size(),2);
        done.clear();QVERIFY(job.start(urls({source}),QUrl::fromLocalFile(dir.path()),4,{}));QVERIFY(finish(job,done));QVERIFY(job.recoveredUrls().isEmpty());
    }
    void rejectsInvalidRequestsAndMissingTools() {
        QTemporaryDir dir;const auto source=dir.filePath("DJI.MP4");put(source,"not media");DjiSloRecovery job;
        QVERIFY(!job.start({},QUrl::fromLocalFile(dir.filePath("out")),4,{}));QVERIFY(!job.start(urls({source}),QUrl::fromLocalFile(dir.filePath("out")),2,{}));QVERIFY(!job.start({QUrl("https://example.com/a.mp4")},QUrl::fromLocalFile(dir.filePath("out")),4,{}));
        QSignalSpy done(&job,&DjiSloRecovery::finished);QVERIFY(job.start(urls({source}),QUrl::fromLocalFile(dir.filePath("out")),4,{}));QVERIFY(finish(job,done));QVERIFY(job.recoveredUrls().isEmpty());
        DjiSloRecovery unavailable("/missing/ffmpeg","/missing/ffprobe");QSignalSpy missing(&unavailable,&DjiSloRecovery::finished);QVERIFY(unavailable.start(urls({source}),QUrl::fromLocalFile(dir.filePath("out")),4,{}));QVERIFY(finish(unavailable,missing));QVERIFY(unavailable.recoveredUrls().isEmpty());QVERIFY(!unavailable.status().isEmpty());
    }
    void destinationRaceSourceChangeAndInvalidOutput_data(){QTest::addColumn<QString>("mode");for(const auto &mode:{"race","source","invalid-output","missing-output"})QTest::newRow(mode)<<QString(mode);}
    void destinationRaceSourceChangeAndInvalidOutput() {
        QFETCH(QString,mode);QTemporaryDir dir;const auto source=dir.filePath("DJI.MP4"),out=dir.filePath("out");put(source,"SOURCE");
        qputenv("ISAAC_DJI_TEST_MODE",mode.toUtf8());const auto reset=qScopeGuard([]{qunsetenv("ISAAC_DJI_TEST_MODE");});DjiSloRecovery job(QCoreApplication::applicationFilePath(),QCoreApplication::applicationFilePath());
        connect(&job,&DjiSloRecovery::changed,&job,[&]{if(job.status().startsWith("Recovering")){if(mode=="race")put(out+"/DJI.MP4","KEEP");if(mode=="source")put(source,"CHANGED SOURCE");}});
        QSignalSpy done(&job,&DjiSloRecovery::finished);QVERIFY(job.start(urls({source}),QUrl::fromLocalFile(out),4,{}));QVERIFY(finish(job,done));QVERIFY(job.recoveredUrls().isEmpty());if(mode=="race")QCOMPARE(read(out+"/DJI.MP4"),QByteArray("KEEP"));else QVERIFY(!QFileInfo::exists(out+"/DJI.MP4"));QCOMPARE(QDir(out).entryList(QDir::Dirs|QDir::Hidden|QDir::NoDotAndDotDot).size(),0);
    }
    void cancellationAndDestructionStopChild() {
        QTemporaryDir dir;const auto source=dir.filePath("DJI.MP4"),out=dir.filePath("out");put(source,"SOURCE");qputenv("ISAAC_DJI_TEST_MODE","wait");const auto reset=qScopeGuard([]{qunsetenv("ISAAC_DJI_TEST_MODE");});
        {DjiSloRecovery job(QCoreApplication::applicationFilePath(),QCoreApplication::applicationFilePath());QSignalSpy done(&job,&DjiSloRecovery::finished);QVERIFY(job.start(urls({source}),QUrl::fromLocalFile(out),4,{}));QTRY_VERIFY(job.status().startsWith("Recovering"));job.cancel();QVERIFY(finish(job,done));QVERIFY(!job.running());QVERIFY(job.recoveredUrls().isEmpty());QVERIFY(job.status().contains("Canceled"));}
        {DjiSloRecovery job(QCoreApplication::applicationFilePath(),QCoreApplication::applicationFilePath());QVERIFY(job.start(urls({source}),QUrl::fromLocalFile(out),4,{}));QTRY_VERIFY(job.status().startsWith("Recovering"));}
        QVERIFY(!QFileInfo::exists(out+"/DJI.MP4"));QCOMPARE(QDir(out).entryList(QDir::Dirs|QDir::Hidden|QDir::NoDotAndDotDot).size(),0);
    }
};

int main(int argc,char **argv) {
    QApplication app(argc,argv);const auto args=app.arguments();const auto mode=qEnvironmentVariable("ISAAC_DJI_TEST_MODE");
    if(!mode.isEmpty()&&args.contains("-show_streams")){
        const bool output=QFileInfo(args.last()).fileName()=="recovered.mp4";const bool invalid=output&&mode=="invalid-output";
        const auto bytes=QJsonDocument(QJsonObject{{"streams",QJsonArray{QJsonObject{{"codec_type","video"},{"codec_name","h264"},{"width",160},{"height",96},{"pix_fmt","yuv420p"},{"nb_read_packets",invalid?"1":"120"},{"duration",output?"1":"4"},{"avg_frame_rate",output?"120/1":"30/1"}}}},{"format",QJsonObject{{"format_name","mov,mp4,m4a,3gp,3g2,mj2"}}}}).toJson();std::fwrite(bytes.constData(),1,bytes.size(),stdout);return 0;
    }
    if(!mode.isEmpty()&&args.contains("-progress")){if(mode=="wait")QThread::sleep(30);if(mode!="missing-output"){QFile f(args.last());if(!f.open(QIODevice::WriteOnly))return 1;f.write("OUTPUT");}return 0;}
    DjiSloRecoveryTest test;return QTest::qExec(&test,argc,argv);
}
#include "dji_slo_recovery_test.moc"
