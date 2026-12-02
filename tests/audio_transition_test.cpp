#include "editor_controller.h"
#include "mlt_engine.h"
#include "quick_timeline.h"
#include "preview.h"
#include <QQuickWindow>
#include <QSignalSpy>
#include <QProcess>
#include <QStandardPaths>
#include <cmath>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

class AudioTransitionTest : public QObject {
    Q_OBJECT
    QString fixture() const { return QDir::current().filePath("tests/fixtures/seek.mp4"); }
private slots:
    void selectedRangeAppliesInsideEndpointsAsOneUndo_data() {
        QTest::addColumn<bool>("reverse");
        QTest::newRow("forward")<<false;QTest::newRow("reverse")<<true;
    }
    void selectedRangeAppliesInsideEndpointsAsOneUndo() {
        QFETCH(bool,reverse);
        EditorController e;QVERIFY(e.importFiles({fixture(),fixture(),fixture(),fixture(),fixture(),fixture()}));
        e.setTransition(1,"circle-open",12);e.setTransition(5,"wipe-right",24);
        QTemporaryDir dir;QVERIFY(e.saveTo(dir.filePath("range.isaac.json")));
        e.selectClip(reverse?4:1);e.selectClip(reverse?1:4,Qt::ControlModifier);e.selectTransition(0);
        const auto range=e.property("transitionRange").toMap();
        QVERIFY2(!range.isEmpty(),"The selected endpoints must expose an editable transition range");
        QCOMPARE(range["type"].toString(),QString("cut"));QCOMPARE(range["first"].toInt(),1);QCOMPARE(range["last"].toInt(),4);QCOMPARE(range["count"].toInt(),3);
        QCOMPARE(e.selectedIndices().size(),2);QVERIFY(!e.dirty());
        bool applied=false;const auto key=range["key"].toString();
        QVERIFY(QMetaObject::invokeMethod(&e,"setTransitionRange",Q_RETURN_ARG(bool,applied),Q_ARG(QString,key),Q_ARG(QString,QString("wipe-left")),Q_ARG(int,18)));
        QVERIFY(applied);QCOMPARE(e.project().clips[1].transitionType,QString("circle-open"));QCOMPARE(e.project().transitionFramesBefore(1),12);
        QCOMPARE(e.project().clips[5].transitionType,QString("wipe-right"));QCOMPARE(e.project().transitionFramesBefore(5),24);
        for(int i:{2,3,4}){QCOMPARE(e.project().clips[i].transitionType,QString("wipe-left"));QCOMPARE(e.project().transitionFramesBefore(i),18);}
        QVERIFY(e.property("noticeCanUndo").toBool());e.undo();QVERIFY(!e.dirty());
        for(int i:{2,3,4})QCOMPARE(e.project().transitionFramesBefore(i),0);
        e.redo();for(int i:{2,3,4})QCOMPARE(e.project().transitionFramesBefore(i),18);
        QVERIFY(e.saveTo(dir.filePath("range.isaac.json")));const auto restored=loadProject(dir.filePath("range.isaac.json"));QVERIFY(restored);
        for(int i:{2,3,4})QCOMPARE(restored->clips[i].transitionType,QString("wipe-left"));
    }
    void rangeFittingReservesOutsideOverlaps() {
        Project p;p.clips={{fixture(),0,1},{fixture(),0,.5},{fixture(),0,1},{fixture(),0,1},{fixture(),0,.5},{fixture(),0,1}};
        QVERIFY(p.setTransition(1,"circle-open",20));QVERIFY(p.setTransition(5,"wipe-right",16));
        QVERIFY(p.setTransitionRange(1,4,"wipe-left",30));
        const QVector<int> expected={0,20,9,30,13,16};for(int i=1;i<6;++i)QCOMPARE(p.transitionFramesBefore(i),expected[i]);
        QCOMPARE(p.clips[1].transitionType,QString("circle-open"));QCOMPARE(p.clips[5].transitionType,QString("wipe-right"));
        QVERIFY(!p.setTransitionRange(1,4,"wipe-left",30));
        QVERIFY(p.setTransitionRange(1,4,"cut",0));QCOMPARE(p.transitionFramesBefore(1),20);QCOMPARE(p.transitionFramesBefore(5),16);
        for(int i:{2,3,4})QCOMPARE(p.transitionFramesBefore(i),0);
    }
    void rangeDoesNotRewriteDistantRequests() {
        Project p;for(int i=0;i<8;++i){p.clips.append({fixture(),0,i==1?.5:1});p.clips.last().transitionFrames=30;}
        QVERIFY(p.setTransitionRange(1,3,"cut",0));
        QCOMPARE(p.transitionFramesBefore(1),14);QCOMPARE(p.transitionFramesBefore(7),29);
        QCOMPARE(p.clips[7].transitionFrames,30);
        p.clips[6].outSeconds=2;p.clips[7].outSeconds=2;QCOMPARE(p.transitionFramesBefore(7),30);
    }
    void rangeFitsShortInteriorCutsTogether() {
        Project p;p.clips={{fixture(),0,1},{fixture(),0,1},{fixture(),0,.5},{fixture(),0,1},{fixture(),0,1},{fixture(),0,1}};
        QVERIFY(p.setTransitionRange(1,4,"dissolve",30));
        QCOMPARE(p.transitionFramesBefore(2),14);QCOMPARE(p.transitionFramesBefore(3),14);QCOMPARE(p.transitionFramesBefore(4),30);
        QVERIFY(p.validate().isEmpty());
        QVERIFY(!p.setTransitionRange(-1,4,"dissolve",30));QVERIFY(!p.setTransitionRange(4,1,"dissolve",30));
        QVERIFY(!p.setTransitionRange(1,6,"dissolve",30));QVERIFY(!p.setTransitionRange(1,4,"invalid",30));QVERIFY(!p.setTransitionRange(1,4,"dissolve",601));
    }
    void rangePreservesConstrainedAndLegacyOutsideTiming_data() {
        QTest::addColumn<bool>("legacy");QTest::newRow("legacy")<<true;QTest::newRow("local-global")<<false;
    }
    void rangePreservesConstrainedAndLegacyOutsideTiming() {
        QFETCH(bool,legacy);Project p;p.clips={{fixture(),0,1},{fixture(),0,.5},{fixture(),0,1},{fixture(),0,1},{fixture(),0,1},{fixture(),0,1}};p.crossfadeFrames=30;
        if(!legacy)for(auto &clip:p.clips)clip.transitionFrames=30;
        const int outsideFirst=14,outsideLast=legacy?14:29;
        QCOMPARE(p.transitionFramesBefore(1),outsideFirst);QCOMPARE(p.transitionFramesBefore(5),outsideLast);
        QVERIFY(p.setTransitionRange(1,4,"cut",0));QCOMPARE(p.transitionFramesBefore(1),outsideFirst);QCOMPARE(p.transitionFramesBefore(5),outsideLast);
        QCOMPARE(p.clips[1].transitionType,QString("dissolve"));QVERIFY(p.validate().isEmpty());
    }
    void rangeRejectsStaleProjectAndSingleCutTargets() {
        EditorController e;QVERIFY(e.importFiles({fixture(),fixture(),fixture()}));e.selectRange(0,2);e.selectTransition(0);
        auto key=e.transitionRange()["key"].toString();e.rotate(90);QVERIFY(!e.setTransitionRange(key,"dissolve",30));
        key=e.transitionRange()["key"].toString();e.selectTransition(1);QVERIFY(!e.setTransitionRange(key,"dissolve",30));
        e.selectTransition(0);QVERIFY(!e.setTransitionRange(key,"dissolve",30));
        QSignalSpy changes(&e,&EditorController::projectChanged);
        QVERIFY(!e.setTransitionRange(e.transitionRange()["key"].toString(),"cut",0));QCOMPARE(changes.count(),0);
        e.selectClip(0);QVERIFY(e.transitionRange().isEmpty());QCOMPARE(e.selectedTransition(),-1);
    }
    void selectedRangeRejectsStaleSelection() {
        EditorController e;QVERIFY(e.importFiles({fixture(),fixture(),fixture(),fixture()}));
        e.selectRange(0,2);e.selectTransition(0);const auto key=e.property("transitionRange").toMap()["key"].toString();QVERIFY(!key.isEmpty());
        e.selectRange(1,3);bool applied=true;
        QVERIFY(QMetaObject::invokeMethod(&e,"setTransitionRange",Q_RETURN_ARG(bool,applied),Q_ARG(QString,key),Q_ARG(QString,QString("dissolve")),Q_ARG(int,30)));
        QVERIFY(!applied);for(int i:{1,2,3})QCOMPARE(e.project().transitionFramesBefore(i),0);
    }
    void selectedRangeExportsOnlyItsEnclosedCuts() {
        QTemporaryDir dir;QString ffmpeg=QStandardPaths::findExecutable("ffmpeg");if(ffmpeg.isEmpty())ffmpeg="/opt/homebrew/bin/ffmpeg";
        for(const QString color:{QString("red"),QString("blue")}){
            QProcess create;create.start(ffmpeg,{"-v","error","-f","lavfi","-i","color=c="+color+":s=160x90:r=60:d=1","-f","lavfi","-i","sine=frequency=440:duration=1","-c:v","libx264","-c:a","aac","-shortest","-y",dir.filePath(color+".mp4")});
            QVERIFY(create.waitForFinished(10000));QCOMPARE(create.exitCode(),0);
        }
        const auto red=dir.filePath("red.mp4"),blue=dir.filePath("blue.mp4");EditorController e;QVERIFY(e.importFiles({blue,red,blue,red,blue,red}));
        e.selectClip(1);e.selectClip(4,Qt::ControlModifier);e.selectTransition(0);QVERIFY(e.setTransitionRange(e.transitionRange()["key"].toString(),"dissolve",18));
        QCOMPARE(e.duration(),306);const auto output=dir.filePath("range.mp4");QVERIFY(e.exportTo(output));QTRY_VERIFY_WITH_TIMEOUT(!e.exporting(),20000);QCOMPARE(e.exportState(),QString("Completed"));
        QString ffprobe=QStandardPaths::findExecutable("ffprobe");if(ffprobe.isEmpty())ffprobe=QFileInfo(ffmpeg).absolutePath()+"/ffprobe";
        QProcess inspect;inspect.start(ffprobe,{"-v","error","-select_streams","v:0","-count_frames","-show_entries","stream=nb_read_frames","-of","csv=p=0",output});
        QVERIFY(inspect.waitForFinished(10000));QCOMPARE(inspect.exitCode(),0);QCOMPARE(inspect.readAllStandardOutput().trimmed().toInt(),306);
        inspect.start(ffprobe,{"-v","error","-select_streams","a:0","-show_entries","stream=codec_name","-of","csv=p=0",output});QVERIFY(inspect.waitForFinished(10000));QCOMPARE(inspect.readAllStandardOutput().trimmed(),QByteArray("aac"));
        Project exported;exported.clips={{output,0,306/60.0}};Mlt::Profile profile;Media::configureOutputProfile(profile,160,90);QString error;
        auto timeline=Media::buildTimeline(exported,profile,&error);QVERIFY2(timeline,qPrintable(error));
        const auto colorAt=[&](int at){timeline->seek(at);std::unique_ptr<Mlt::Frame> frame(timeline->get_frame());auto format=mlt_image_rgba;int w=160,h=90;uint8_t *pixels=nullptr;if(mlt_frame_get_image(frame->get_frame(),&pixels,&format,&w,&h,0)||!pixels)return QColor();return QImage(pixels,w,h,w*4,QImage::Format_RGBA8888).pixelColor(w/2,h/2);};
        for(int frame:{111,153,195}){const auto color=colorAt(frame);QVERIFY(color.red()>70&&color.blue()>70);}
        QVERIFY(colorAt(59).blue()>200);QVERIFY(colorAt(60).red()>200);QVERIFY(colorAt(245).blue()>200);QVERIFY(colorAt(246).red()>200);
    }
    void globalCrossfadeExportsAppendedAndSplitCuts_data() {
        QTest::addColumn<bool>("shortClip");
        QTest::newRow("all-full-duration")<<false;
        QTest::newRow("short-clip-preserves-distant-fade")<<true;
    }
    void globalCrossfadeExportsAppendedAndSplitCuts() {
        QFETCH(bool,shortClip);
        QTemporaryDir dir;const auto source=dir.filePath("red-blue.mp4");
        QString ffmpeg=QStandardPaths::findExecutable("ffmpeg");if(ffmpeg.isEmpty())ffmpeg="/opt/homebrew/bin/ffmpeg";
        QProcess create;create.start(ffmpeg,{"-v","error","-f","lavfi","-i",
            "color=c=red:s=160x90:r=60:d=1[red];color=c=blue:s=160x90:r=60:d=1[blue];[red][blue]concat=n=2:v=1:a=0",
            "-c:v","libx264","-an","-y",source});
        QVERIFY(create.waitForFinished(10000));QVERIFY2(create.exitCode()==0,create.readAllStandardError());

        EditorController e;QVERIFY(e.importMedia({source}));QVERIFY(e.appendSource());
        e.selectClip(0);e.seek(60);e.split();QCOMPARE(e.project().clips.size(),2);
        e.selectSource(0);e.setSourceRange(0,60);QVERIFY(e.appendSource());
        e.setSourceRange(60,120);QVERIFY(e.appendSource());
        e.setTransition(3,"dissolve",8);e.setTransition(3,"cut",0);
        if(shortClip)QVERIFY(e.trimClip(1,1,1.25));
        for(int i=1;i<4;++i)QCOMPARE(e.project().transitionFramesBefore(i),0);

        e.setCrossfade(.25);
        const QVector<int> overlaps=shortClip?QVector<int>{7,7,15}:QVector<int>{15,15,15};
        const int total=shortClip?166:195;
        for(int i=1;i<4;++i)QCOMPARE(e.project().transitionFramesBefore(i),overlaps[i-1]);
        QCOMPARE(e.duration(),total);
        const auto saved=dir.filePath("all-cuts.isaac.json");QVERIFY(e.saveTo(saved));
        QString error;const auto restored=loadProject(saved,&error);QVERIFY2(restored,qPrintable(error));
        for(int i=1;i<4;++i)QCOMPARE(restored->transitionFramesBefore(i),overlaps[i-1]);

        QVERIFY(e.loadFrom(saved));
        const auto output=dir.filePath("all-cuts.mp4");QVERIFY(e.exportTo(output));
        QTRY_VERIFY_WITH_TIMEOUT(!e.exporting(),20000);
        QVERIFY2(e.exportState()=="Completed",qPrintable(e.notice()));
        QString ffprobe=QStandardPaths::findExecutable("ffprobe");if(ffprobe.isEmpty())ffprobe=QStandardPaths::findExecutable("ffprobe",{QFileInfo(ffmpeg).absolutePath()});
        QProcess inspect;inspect.start(ffprobe,{"-v","error","-select_streams","v:0","-count_frames","-show_entries","stream=nb_read_frames","-of","csv=p=0",output});
        QVERIFY(inspect.waitForFinished(10000));QCOMPARE(inspect.exitCode(),0);QCOMPARE(inspect.readAllStandardOutput().trimmed().toInt(),total);
        Project exported;exported.clips={{output,0,total/60.0}};
        Mlt::Profile profile;Media::configureOutputProfile(profile,160,90);
        auto timeline=Media::buildTimeline(exported,profile,&error);QVERIFY2(timeline,qPrintable(error));
        QCOMPARE(timeline->get_playtime(),total);
        // Independently derived midpoints of all three overlaps, with and without a short second clip.
        const QVector<int> samples=shortClip?QVector<int>{56,64,113}:QVector<int>{52,97,142};
        for(int at:samples) {
            timeline->seek(at);std::unique_ptr<Mlt::Frame> frame(timeline->get_frame());
            auto format=mlt_image_rgba;int w=160,h=90;uint8_t *pixels=nullptr;
            QCOMPARE(mlt_frame_get_image(frame->get_frame(),&pixels,&format,&w,&h,0),0);QVERIFY(pixels);
            const auto color=QImage(pixels,w,h,w*4,QImage::Format_RGBA8888).pixelColor(w/2,h/2);
            QVERIFY2(color.red()>70&&color.blue()>70&&color.red()+color.blue()>210,qPrintable(QString("No crossfade in exported frame %1: %2").arg(at).arg(color.name())));
        }
        e.setCrossfade(0);QCOMPARE(e.duration(),shortClip?195:240);
        for(int i=1;i<4;++i)QCOMPARE(e.project().transitionFramesBefore(i),0);
        e.undo();QCOMPARE(e.duration(),total);
    }
    void oneFrameClipDoesNotRemoveDistantCrossfades() {
        EditorController e;QVERIFY(e.importFiles({fixture(),fixture(),fixture(),fixture()}));
        QVERIFY(e.trimClip(1,0,1./60));e.setCrossfade(.5);
        QCOMPARE(e.project().transitionFramesBefore(1),0);
        QCOMPARE(e.project().transitionFramesBefore(2),0);
        QCOMPARE(e.project().transitionFramesBefore(3),30);
        e.selectTransition(1);QVERIFY(e.currentTransition().value("shortened").toBool());
        QCOMPARE(e.currentTransition().value("requestedFrames").toInt(),30);
    }
    void bulkFeedbackCountsShortenedCutsAndScopesUndo() {
        EditorController e;QVERIFY(e.importFiles({fixture(),fixture(),fixture(),fixture(),fixture()}));
        QVERIFY(e.trimClip(1,0,.5));e.setCrossfade(.5);
        QVERIFY(e.notice().contains("0.5 s"));QVERIFY(e.notice().contains("4 existing cuts"));QVERIFY(e.notice().contains("2 shortened"));
        QVERIFY(e.property("noticeCanUndo").toBool());
        QCOMPARE(e.project().transitionFramesBefore(1),14);QCOMPARE(e.project().transitionFramesBefore(2),14);
        QCOMPARE(e.project().transitionFramesBefore(3),30);QCOMPARE(e.project().transitionFramesBefore(4),30);
        e.rotate(90);QVERIFY(!e.property("noticeCanUndo").toBool());QVERIFY(e.notice().isEmpty());
        e.undo();QVERIFY(!e.property("noticeCanUndo").toBool());
        e.setCrossfade(.25);QVERIFY(e.property("noticeCanUndo").toBool());
        e.dismissNotice();QVERIFY(!e.property("noticeCanUndo").toBool());
        e.setCrossfade(.75);QVERIFY(e.property("noticeCanUndo").toBool());
        QVERIFY(!e.trimClip(0,0,1000));QVERIFY(!e.property("noticeCanUndo").toBool());
        e.setCrossfade(.75);QVERIFY(!e.property("noticeCanUndo").toBool());
        e.undo();QCOMPARE(e.project().crossfadeFrames,15);
    }
    void bulkApplyOnlyAffectsExistingCuts_data() {
        QTest::addColumn<bool>("libraryAppend");
        QTest::newRow("library-append")<<true;
        QTest::newRow("import-and-append")<<false;
    }
    void bulkApplyOnlyAffectsExistingCuts() {
        QFETCH(bool,libraryAppend);
        EditorController e;QVERIFY(e.importFiles({fixture(),fixture()}));e.setCrossfade(.25);
        if(libraryAppend){e.selectSource(0);e.setSourceRange(0,60);QVERIFY(e.appendSource());}
        else QVERIFY(e.importFiles({fixture()}));
        QCOMPARE(e.project().transitionFramesBefore(1),15);QCOMPARE(e.project().transitionFramesBefore(2),0);
        e.selectClip(0);e.seek(30);e.split();QCOMPARE(e.project().clips.size(),4);
        QCOMPARE(e.project().transitionFramesBefore(1),0);QCOMPARE(e.project().transitionFramesBefore(2),15);
        e.setCrossfade(.25);for(int i=1;i<4;++i)QCOMPARE(e.project().transitionFramesBefore(i),15);
    }
    void inheritedProjectsKeepTheirTimingUntilExplicitApply() {
        QTemporaryDir dir;Project old;
        old.clips={{fixture(),0,2},{fixture(),0,.5},{fixture(),0,2},{fixture(),0,2}};old.crossfadeFrames=30;
        const auto saved=dir.filePath("inherited.json");QVERIFY(saveProject(old,saved));
        EditorController e;QVERIFY(e.loadFrom(saved));QCOMPARE(e.duration(),348);
        QCOMPARE(e.project().transitionFramesBefore(3),14);
        e.setCrossfade(.5);QCOMPARE(e.project().transitionFramesBefore(3),30);QCOMPARE(e.duration(),332);
        e.undo();QCOMPARE(e.duration(),348);
    }
    void offlineAudioKeepsDurationWithoutLibraryEntry() {
        QTemporaryDir dir;const auto audio=dir.filePath("narration.wav"),replacement=dir.filePath("moved.wav"),shortAudio=dir.filePath("short.wav");
        QString ffmpeg=QStandardPaths::findExecutable("ffmpeg");if(ffmpeg.isEmpty())ffmpeg="/opt/homebrew/bin/ffmpeg";
        QProcess create;create.start(ffmpeg,{"-v","error","-f","lavfi","-i","sine=duration=1.5:sample_rate=48000","-c:a","pcm_s16le","-y",audio});
        QVERIFY(create.waitForFinished(10000));QCOMPARE(create.exitCode(),0);
        create.start(ffmpeg,{"-v","error","-i",audio,"-t","0.5","-y",shortAudio});QVERIFY(create.waitForFinished(10000));QCOMPARE(create.exitCode(),0);
        EditorController e;QVERIFY(e.importFiles({fixture()}));e.setVoicePath(audio);e.setVoiceStart(.25);e.setMusicPath(audio);e.updateAudio(2,{{"loopToEnd",false},{"fadeOutFrames",30}});
        for(const auto &asset:e.project().assets)QVERIFY(asset.path!=audio);
        const auto project=dir.filePath("audio.isaac.json");QVERIFY(e.saveTo(project));
        const auto saved=loadProject(project);QVERIFY(saved);QCOMPARE(saved->voiceDurationFrames,90);QCOMPARE(saved->musicDurationFrames,90);
        QFile data(project);QVERIFY(data.open(QIODevice::ReadOnly));auto json=QJsonDocument::fromJson(data.readAll()).object();data.close();
        const auto writeJson=[&]{if(!data.open(QIODevice::WriteOnly|QIODevice::Truncate))return false;const auto written=data.write(QJsonDocument(json).toJson());data.close();return written>0;};
        for(const auto &bad:{QJsonValue(-1),QJsonValue("90"),QJsonValue(90.5),QJsonValue(86400*60+1)}){json["voiceDurationFrames"]=bad;QVERIFY(writeJson());QVERIFY(!loadProject(project));}
        json.remove("voiceDurationFrames");json.remove("musicDurationFrames");QVERIFY(writeJson());
        EditorController legacy;QVERIFY(legacy.loadFrom(project));QCOMPARE(legacy.project().voiceDurationFrames,90);QCOMPARE(legacy.project().musicDurationFrames,90);QVERIFY(!legacy.dirty());QVERIFY(legacy.saveTo(project));
        QVERIFY(QFile::rename(audio,replacement));
        EditorController offline;QVERIFY(offline.loadFrom(project));QCOMPARE(offline.voiceDuration(),1.5);
        offline.selectAudio(1);QCOMPARE(offline.currentAudio()["playableFrames"].toInt(),90);QCOMPARE(offline.project().voiceStartSeconds,.25);
        offline.selectAudio(2);QCOMPARE(offline.currentAudio()["playableFrames"].toInt(),90);QCOMPARE(offline.currentAudio()["fadeOutFrames"].toInt(),30);
        QuickTimeline timeline;offline.attachTimeline(&timeline);QVERIFY(!timeline.audioRect(1).isEmpty());QVERIFY(!timeline.audioRect(2).isEmpty());
        QVERIFY(!offline.relinkMedia(audio,shortAudio));QVERIFY(!offline.dirty());
        QVERIFY(offline.relinkMedia(audio,replacement));offline.undo();QCOMPARE(offline.project().voicePath,audio);QCOMPARE(offline.voiceDuration(),1.5);
        offline.setVoicePath({});offline.undo();QCOMPARE(offline.voiceDuration(),1.5);
    }
    void fadesClampAfterTrimsAndSplitHasNoNewAudioFade() {
        EditorController e;QVERIFY(e.importFiles({fixture()}));e.selectClip(0);e.updateAudio(0,{{"fadeInFrames",90},{"fadeOutFrames",90}});
        QVERIFY(e.trimClip(0,0,.5));QCOMPARE(e.project().clips[0].audio.fadeInFrames,30);QCOMPARE(e.project().clips[0].audio.fadeOutFrames,30);
        e.undo();e.seek(60);e.split();QCOMPARE(e.project().clips.size(),2);QCOMPARE(e.project().clips[0].audio.fadeOutFrames,0);QCOMPARE(e.project().clips[1].audio.fadeInFrames,0);
    }
    void controlsRoundtripClampAndSoloStayOutOfSavedMix() {
        EditorController e;QVERIFY(e.importFiles({fixture(),fixture()}));e.setVoicePath(fixture());e.setMusicPath(fixture());
        QVERIFY(QMetaObject::invokeMethod(&e,"updateAudio",Qt::DirectConnection,Q_ARG(int,1),Q_ARG(QVariantMap,QVariantMap({{"gainDb",-7.5},{"muted",true},{"fadeInFrames",999},{"fadeOutFrames",18}}))));
        QCOMPARE(e.project().voiceAudio.gainDb,-7.5);QVERIFY(e.project().voiceAudio.muted);QVERIFY(e.project().voiceAudio.fadeInFrames<=120);
        e.selectClip(0);e.updateAudio(0,{{"gainDb",-3.},{"muted",true}});e.updateAudio(2,{{"loopToEnd",false},{"fadeOutFrames",15}});
        QTemporaryDir dir;const auto file=dir.filePath("roundtrip.json");QVERIFY(e.saveTo(file));
        const auto a=e.project().voiceAudio;auto loaded=loadProject(file);QVERIFY(loaded);QCOMPARE(loaded->voiceAudio,a);QVERIFY(loaded->clips[0].audio.muted);QVERIFY(!loaded->musicLoopToEnd);QCOMPARE(loaded->musicFadeOutFrames,15);
        e.setSolo(1);QCOMPARE(e.soloLane(),1);QVERIFY(!e.dirty());QCOMPARE(e.project().voiceAudio,a);QVERIFY(e.saveTo(file));
        loaded=loadProject(file);QVERIFY(loaded);QCOMPARE(loaded->voiceAudio,a);QVERIFY(loaded->clips[0].audio.muted);
        e.setSolo(1);QCOMPARE(e.soloLane(),-1);QVERIFY(!e.dirty());
        e.updateAudio(1,{{"gainDb",-7.5}});QVERIFY(!e.dirty());
        e.beginAudioGesture();e.updateAudio(1,{{"gainDb",-20.}});e.updateAudio(1,{{"fadeInFrames",-1}});e.endAudioGesture(false);
        QCOMPARE(e.project().voiceAudio,a);QVERIFY(!e.dirty());
    }
    void liveMasterMeterReportsAndResetsClipping() {
        Mlt::Profile profile;Media::configureOutputProfile(profile,160,90);
        EditorController e;QVERIFY(e.importFiles({fixture()}));
        auto *preview=e.findChild<Preview *>();QVERIFY(preview);
        QVERIFY(QMetaObject::invokeMethod(preview,"audioPeak",Qt::DirectConnection,Q_ARG(double,1.2)));
        QVERIFY(e.masterClipped());QVERIFY(e.masterPeak()>0);e.resetClipping();QVERIFY(!e.masterClipped());
        QVERIFY(QMetaObject::invokeMethod(preview,"audioPeak",Qt::DirectConnection,Q_ARG(double,.25)));
        QVERIFY(e.masterPeak()<-11&&e.masterPeak()>-13);QVERIFY(!e.masterClipped());
    }
    void renderedNeighborTransitionsPreserveOnePlayableFrame() {
        QTemporaryDir dir;QString ffmpeg=QStandardPaths::findExecutable("ffmpeg");if(ffmpeg.isEmpty())ffmpeg="/opt/homebrew/bin/ffmpeg";
        for(const QString color:{QString("red"),QString("blue")}){QProcess create;create.start(ffmpeg,{"-v","error","-f","lavfi","-i","color=c="+color+":s=160x90:r=60:d=1","-c:v","libx264","-an","-y",dir.filePath(color+".mp4")});QVERIFY(create.waitForFinished(10000));QCOMPARE(create.exitCode(),0);}
        Project p;p.clips={{dir.filePath("red.mp4"),0,1},{dir.filePath("blue.mp4"),0,1},{dir.filePath("red.mp4"),0,1}};
        QVERIFY(p.setTransition(1,"dissolve",30));QVERIFY(p.setTransition(2,"dissolve",50));
        QCOMPARE(p.transitionFramesBefore(1),30);QCOMPARE(p.transitionFramesBefore(2),29);QCOMPARE(p.durationFrames(),121);
        Mlt::Profile profile;Media::configureOutputProfile(profile,160,90);QString error;auto timeline=Media::buildTimeline(p,profile,&error);QVERIFY2(timeline,qPrintable(error));QCOMPARE(timeline->get_playtime(),121);
        auto colorAt=[&](Mlt::Tractor &t,int at){t.seek(at);std::unique_ptr<Mlt::Frame> frame(t.get_frame());auto format=mlt_image_rgba;int w=160,h=90;uint8_t *pixels=nullptr;if(mlt_frame_get_image(frame->get_frame(),&pixels,&format,&w,&h,0)||!pixels)return QColor();return QImage(pixels,w,h,w*4,QImage::Format_RGBA8888).pixelColor(w/2,h/2);};
        auto a=colorAt(*timeline,45),b=colorAt(*timeline,75);QVERIFY(a.red()>50&&a.blue()>50);QVERIFY(b.red()>50&&b.blue()>50);QVERIFY(colorAt(*timeline,120).red()>200);
        const auto output=dir.filePath("cuts.mp4");QVERIFY2(Media::exportMp4(p,output,{},&error),qPrintable(error));
        Project exported;exported.clips={{output,0,121/60.0}};auto rendered=Media::buildTimeline(exported,profile,&error);QVERIFY2(rendered,qPrintable(error));QCOMPARE(rendered->get_playtime(),121);
        auto c=colorAt(*rendered,45);QVERIFY(std::abs(c.red()-a.red())<15&&std::abs(c.blue()-a.blue())<15);
        QVERIFY(p.setTransition(1,"cut",0));QCOMPARE(p.transitionFramesBefore(1),0);QCOMPARE(p.transitionFramesBefore(2),29);
    }
    void overlayAudioUsesSourceTrimGainFadesAndOriginalWithProxy() {
        QTemporaryDir dir;const auto media=dir.filePath("narration.mov"),proxy=dir.filePath("silent.mp4"),base=dir.filePath("base.mp4");
        QString ffmpeg=QStandardPaths::findExecutable("ffmpeg");if(ffmpeg.isEmpty())ffmpeg="/opt/homebrew/bin/ffmpeg";
        QProcess create;create.start(ffmpeg,{"-v","error","-f","lavfi","-i","color=c=blue:s=160x90:r=60:d=3","-f","lavfi","-i","aevalsrc=if(lt(t\\,0.5)\\,0\\,0.4*sin(2*PI*600*t)):s=48000:d=3","-c:v","libx264","-c:a","pcm_s16le","-y",media});
        QVERIFY(create.waitForFinished(20000));QVERIFY2(create.exitCode()==0,create.readAllStandardError());
        create.start(ffmpeg,{"-v","error","-i",media,"-an","-c:v","copy","-y",proxy});QVERIFY(create.waitForFinished(10000));QCOMPARE(create.exitCode(),0);
        create.start(ffmpeg,{"-v","error","-f","lavfi","-i","color=c=red:s=160x90:r=60:d=3","-c:v","libx264","-y",base});QVERIFY(create.waitForFinished(10000));QCOMPARE(create.exitCode(),0);
        Mlt::Profile profile;Media::configureOutputProfile(profile,160,90);
        auto peak=[&](const Project &p,int at){QString error;auto t=Media::buildTimeline(p,profile,&error);if(!t)return -1.;t->set_speed(1);t->seek(at);std::unique_ptr<Mlt::Frame> f(t->get_frame());mlt_audio_format format=mlt_audio_f32le;int rate=48000,channels=2,samples=800;auto *data=static_cast<float*>(f->get_audio(format,rate,channels,samples));if(!data)return -2.;double value=0;for(int i=0;i<samples*channels;++i)value=std::max(value,double(std::abs(data[i])));return value;};
        Project p;p.clips={{base,0,3}};VisualOverlay o;o.path=media;o.sourceInFrame=60;o.startFrame=30;o.durationFrames=90;o.audio={0,false,0,0};o.transform.scale.value=.3;o.transform.x.value=.8;o.transform.y.value=.8;p.visualOverlays={o};
        const double baseline=peak(p,60);QVERIFY(baseline>.25&&baseline<.5);QVERIFY(peak(p,29)<.00001);QVERIFY(peak(p,120)<.00001);
        p.visualOverlays[0].audio.gainDb=-6;QVERIFY(std::abs(peak(p,60)/baseline-.5012)<.03);
        p.visualOverlays[0].audio.muted=true;QVERIFY(peak(p,60)<.00001);p.visualOverlays[0].audio={0,false,30,30};
        QVERIFY(peak(p,30)<baseline*.04);QVERIFY(peak(p,119)<baseline*.04);
        p.visualOverlays[0].path=proxy;p.visualOverlays[0].sourceInFrame=0;p.visualOverlays[0].sourceFrameOffset=60;p.visualOverlays[0].audioSourcePath=media;
        QVERIFY(std::abs(peak(p,60)-baseline)<.01);p.visualLaneVisible[0]=false;QVERIFY(std::abs(peak(p,60)-baseline)<.01);
        auto original=p;original.visualLaneVisible[0]=true;original.visualOverlays[0].path=media;original.visualOverlays[0].sourceInFrame=60;original.visualOverlays[0].sourceFrameOffset=0;original.visualOverlays[0].audioSourcePath.clear();
        const auto output=dir.filePath("mix.mp4");QString error;QVERIFY2(Media::exportMp4(original,output,{},&error),qPrintable(error));Project exported;exported.clips={{output,0,3}};
        QVERIFY(std::abs(peak(exported,60)-baseline)<baseline*.08);QVERIFY(peak(exported,15)<baseline*.02);QVERIFY(peak(exported,145)<baseline*.02);
        auto color=[&](const Project &edit,int at,int x,int y){auto t=Media::buildTimeline(edit,profile);if(!t)return QColor{};t->seek(at);std::unique_ptr<Mlt::Frame> f(t->get_frame());auto format=mlt_image_rgba;int w=160,h=90;uint8_t *pixels=nullptr;if(mlt_frame_get_image(f->get_frame(),&pixels,&format,&w,&h,0)||!pixels)return QColor{};return QImage(pixels,w,h,w*4,QImage::Format_RGBA8888).pixelColor(x,y);};
        for(int at:{15,60,145}){const auto expected=color(original,at,128,72),actual=color(exported,at,128,72);QVERIFY(std::abs(expected.blue()-actual.blue())<18);QVERIFY(std::abs(expected.red()-actual.red())<18);if(at==60)QVERIFY(actual.blue()>220);else QVERIFY(actual.red()>220);}
        QVERIFY(color(exported,60,80,45).red()>220);
        p.visualOverlays.append(p.visualOverlays[0]);QVERIFY(std::abs(peak(p,60)-baseline*2)<.02);
        p.visualOverlays[0].audio.muted=true;p.visualOverlays[1].audio.muted=true;QVERIFY(peak(p,60)<.00001);
        p.visualOverlays.resize(1);p.visualOverlays[0].audio={0,false,0,0};p.visualOverlays[0].audioSourcePath.clear();p.visualOverlays[0].sourceFrameOffset=0;QVERIFY(peak(p,60)<.00001);
    }
    void renderedAudioHasGainMuteFadesAndLoop() {
        QTemporaryDir dir;const auto media=dir.filePath("tone.mov");const auto wav=dir.filePath("voice.wav");
        QString ffmpeg=QStandardPaths::findExecutable("ffmpeg");if(ffmpeg.isEmpty())ffmpeg="/opt/homebrew/bin/ffmpeg";
        QProcess create;create.start(ffmpeg,{"-v","error","-f","lavfi","-i","color=c=red:s=160x90:r=60:d=3","-f","lavfi","-i","sine=frequency=600:sample_rate=48000:duration=3","-af","volume=4","-c:v","libx264","-c:a","pcm_s16le","-y",media});
        QVERIFY(create.waitForFinished(20000));QVERIFY2(create.exitCode()==0,create.readAllStandardError());
        create.start(ffmpeg,{"-v","error","-i",media,"-vn","-t","1","-c:a","pcm_s16le","-y",wav});QVERIFY(create.waitForFinished(10000));QCOMPARE(create.exitCode(),0);
        Mlt::Profile profile;Media::configureOutputProfile(profile,160,90);
        auto peak=[&](const Project &p,int at){QString error;auto t=Media::buildTimeline(p,profile,&error);if(!t)return -1.;t->set_speed(1);t->seek(at);std::unique_ptr<Mlt::Frame> f(t->get_frame());mlt_audio_format format=mlt_audio_f32le;int rate=48000,channels=2,samples=800;auto *data=static_cast<float*>(f->get_audio(format,rate,channels,samples));if(!data||format!=mlt_audio_f32le)return -2.;double value=0;for(int i=0;i<samples*channels;++i)value=std::max(value,double(std::abs(data[i])));return value;};
        Project p;p.clips={{media,0,3}};const double baseline=peak(p,30);QVERIFY(baseline>.3&&baseline<.6);
        p.clips[0].audio.gainDb=-6;QVERIFY(std::abs(peak(p,30)/baseline-.5012)<.03);
        p.clips[0].audio.muted=true;QVERIFY(peak(p,30)<.00001);
        p.clips[0].audio={};p.clips[0].audio.fadeInFrames=60;p.clips[0].audio.fadeOutFrames=60;
        QVERIFY(peak(p,0)<baseline*.03);QVERIFY(peak(p,30)>baseline*.4&&peak(p,30)<baseline*.6);QVERIFY(peak(p,179)<baseline*.03);
        p.clips[0].audio.muted=true;p.voicePath=wav;p.voiceStartSeconds=1;p.voiceAudio.gainDb=-6;
        QVERIFY(peak(p,30)<.00001);QVERIFY(peak(p,90)>baseline*.45&&peak(p,90)<baseline*.55);QVERIFY(peak(p,150)<.00001);
        p.voicePath.clear();p.musicPath=wav;p.musicDb=0;p.musicLoopToEnd=true;QVERIFY(peak(p,150)>baseline*.9);
        p.musicLoopToEnd=false;QVERIFY(peak(p,150)<.00001);
        p.musicLoopToEnd=true;p.musicFadeOutFrames=60;QVERIFY(peak(p,179)<baseline*.03);
        QString error;const auto output=dir.filePath("mix.mp4");QVERIFY2(Media::exportMp4(p,output,{},&error),qPrintable(error));
        Project exported;exported.clips={{output,0,3}};QVERIFY(std::abs(peak(exported,90)-peak(p,90))<baseline*.08);QVERIFY(peak(exported,179)<baseline*.08);
        EditorController e;QVERIFY(e.importFiles({media}));e.selectClip(0);e.updateAudio(0,{{"gainDb",12.}});e.togglePlayback();
        QTRY_VERIFY_WITH_TIMEOUT(e.masterClipped(),3000);e.togglePlayback();e.resetClipping();QVERIFY(!e.masterClipped());

    }
    void directAudioAndTransitionGesturesEmitPreviewAndCancel() {
        QQuickWindow window;window.resize(1000,420);QuickTimeline view(window.contentItem());view.setSize({1000,420});
        Project p;p.clips={{"a.mp4",0,4},{"b.mp4",0,4}};p.voicePath="voice.wav";p.musicPath="music.wav";p.crossfadeFrames=30;
        view.setProject(p,{4,4},3);window.show();QTest::qWait(20);
        QRectF audio;QVERIFY(QMetaObject::invokeMethod(&view,"audioRect",Qt::DirectConnection,Q_RETURN_ARG(QRectF,audio),Q_ARG(int,1)));
        QSignalSpy starts(&view,SIGNAL(audioGestureStarted()));QSignalSpy moves(&view,SIGNAL(audioPreviewRequested(int,QVariantMap)));QSignalSpy ends(&view,SIGNAL(audioGestureFinished(bool)));
        const auto center=audio.center().toPoint()+QPoint(0,8);
        QTest::mousePress(&window,Qt::LeftButton,Qt::NoModifier,center);QTest::mouseMove(&window,center+QPoint(70,0),1);
        QVERIFY(moves.size()>0);QTest::mouseRelease(&window,Qt::LeftButton,Qt::NoModifier,center+QPoint(70,0));
        QCOMPARE(starts.size(),1);QCOMPARE(ends.size(),1);QCOMPARE(ends[0][0].toBool(),false);QVERIFY(moves.last()[1].toMap()["startFrame"].toInt()>0);
        QTest::mousePress(&window,Qt::LeftButton,Qt::NoModifier,center);QTest::mouseMove(&window,center+QPoint(90,0),1);QTest::keyClick(&window,Qt::Key_Escape);
        QCOMPARE(ends.size(),2);QCOMPARE(ends[1][0].toBool(),true);
        QRectF transition;QVERIFY(QMetaObject::invokeMethod(&view,"transitionRect",Qt::DirectConnection,Q_RETURN_ARG(QRectF,transition),Q_ARG(int,1)));
        QSignalSpy cutMoves(&view,&QuickTimeline::transitionPreviewRequested);
        const auto edge=QPoint(qRound(transition.right()-2),qRound(transition.center().y()));
        QTest::mousePress(&window,Qt::LeftButton,Qt::NoModifier,edge);QTest::mouseMove(&window,edge+QPoint(30,0),1);
        QVERIFY(cutMoves.size()>0);QTest::mouseRelease(&window,Qt::LeftButton,Qt::NoModifier,edge+QPoint(30,0));
        QCOMPARE(cutMoves.last()[1].toString(),"dissolve");QVERIFY(cutMoves.last()[2].toInt()>30);
    }
    void localCutsDoNotShortenDistantCuts() {
        QTemporaryDir dir; const auto file=dir.filePath("local.json");
        QJsonArray clips;
        for(double seconds:{3.,1.,3.,3.,3.}) clips.append(QJsonObject{{"path","a.mp4"},{"in",0},{"out",seconds}});
        auto c=clips[1].toObject();c["transitionFrames"]=20;c["transitionType"]="dissolve";clips[1]=c;
        c=clips[2].toObject();c["transitionFrames"]=20;c["transitionType"]="dissolve";clips[2]=c;
        c=clips[3].toObject();c["transitionFrames"]=48;c["transitionType"]="dissolve";clips[3]=c;
        c=clips[4].toObject();c["transitionFrames"]=48;c["transitionType"]="dissolve";clips[4]=c;
        QFile f(file);QVERIFY(f.open(QIODevice::WriteOnly));f.write(QJsonDocument(QJsonObject{{"version",6},{"clips",clips}}).toJson());f.close();
        QString error;auto p=loadProject(file,&error);QVERIFY2(p,qPrintable(error));
        QCOMPARE(p->transitionFramesBefore(1),20);QCOMPARE(p->transitionFramesBefore(2),20);
        QCOMPARE(p->transitionFramesBefore(4),48);QCOMPARE(p->durationFrames(),644);
        QVERIFY(p->splitClip(3,80));QCOMPARE(p->transitionFramesBefore(4),0);QCOMPARE(p->durationFrames(),644);
        QVERIFY(saveProject(*p,file,&error));auto roundtrip=loadProject(file,&error);QVERIFY(roundtrip);QCOMPARE(roundtrip->durationFrames(),644);
    }
    void audioGestureIsTemporaryAndCommitsOnce() {
        EditorController e;QVERIFY(e.importFiles({fixture()}));e.setVoicePath(fixture());
        const auto before=e.project().voiceStartSeconds;
        QVERIFY(QMetaObject::invokeMethod(&e,"beginAudioGesture",Qt::DirectConnection));
        QVariantMap fields{{"gainDb",-9.0},{"fadeInFrames",12},{"startFrame",30}};
        QVERIFY(QMetaObject::invokeMethod(&e,"updateAudio",Qt::DirectConnection,Q_ARG(int,1),Q_ARG(QVariantMap,fields)));
        QCOMPARE(e.project().voiceStartSeconds,before);
        QVERIFY(QMetaObject::invokeMethod(&e,"endAudioGesture",Qt::DirectConnection,Q_ARG(bool,false)));
        QCOMPARE(e.project().voiceStartSeconds,.5);e.undo();QCOMPARE(e.project().voiceStartSeconds,before);
        e.redo();QVERIFY(QMetaObject::invokeMethod(&e,"beginAudioGesture",Qt::DirectConnection));
        fields["startFrame"]=60;QVERIFY(QMetaObject::invokeMethod(&e,"updateAudio",Qt::DirectConnection,Q_ARG(int,1),Q_ARG(QVariantMap,fields)));
        QVERIFY(QMetaObject::invokeMethod(&e,"endAudioGesture",Qt::DirectConnection,Q_ARG(bool,true)));
        QCOMPARE(e.project().voiceStartSeconds,.5);
    }
    void fullyClampedTransitionRequestCreatesNoHistory() {
        EditorController e;QVERIFY(e.importFiles({fixture(),fixture()}));QVERIFY(e.trimClip(0,0,.5));QVERIFY(e.trimClip(1,0,.5));e.setCrossfade(.5);
        QTemporaryDir dir;QVERIFY(e.saveTo(dir.filePath("clean.json")));QCOMPARE(e.project().transitionFramesBefore(1),29);
        e.setTransition(1,"dissolve",600);QCOMPARE(e.project().transitionFramesBefore(1),29);QVERIFY(!e.dirty());
    }
    void transitionPreviewTargetsOnlyTheCurrentCutAndRevertsToStart() {
        EditorController e;QVERIFY(e.importFiles({fixture(),fixture(),fixture()}));e.setCrossfade(.5);
        e.beginAudioGesture();e.setTransition(1,"dissolve",12);e.setTransition(2,"dissolve",18);e.endAudioGesture(false);
        QCOMPARE(e.project().transitionFramesBefore(1),30);QCOMPARE(e.project().transitionFramesBefore(2),18);
        e.undo();QCOMPARE(e.project().transitionFramesBefore(2),30);
        e.beginAudioGesture();e.setTransition(1,"dissolve",12);e.setTransition(1,"dissolve",30);e.endAudioGesture(false);
        QCOMPARE(e.project().transitionFramesBefore(1),30);QCOMPARE(e.undoText(),QString("Crossfade duration"));
    }
    void transitionCommandAndCanceledDragKeepHistory() {
        EditorController e;QVERIFY(e.importFiles({fixture(),fixture(),fixture()}));e.setCrossfade(.5);
        QVERIFY(QMetaObject::invokeMethod(&e,"setTransition",Qt::DirectConnection,Q_ARG(int,1),Q_ARG(QString,QString("dissolve")),Q_ARG(int,12)));
        QCOMPARE(e.project().transitionFramesBefore(1),12);QCOMPARE(e.project().transitionFramesBefore(2),30);
        e.undo();QCOMPARE(e.project().transitionFramesBefore(1),30);e.redo();
        QVERIFY(QMetaObject::invokeMethod(&e,"beginAudioGesture",Qt::DirectConnection));
        QVERIFY(QMetaObject::invokeMethod(&e,"setTransition",Qt::DirectConnection,Q_ARG(int,1),Q_ARG(QString,QString("cut")),Q_ARG(int,0)));
        QVERIFY(QMetaObject::invokeMethod(&e,"endAudioGesture",Qt::DirectConnection,Q_ARG(bool,true)));
        QCOMPARE(e.project().transitionFramesBefore(1),12);
    }
};
QTEST_MAIN(AudioTransitionTest)
#include "audio_transition_test.moc"
