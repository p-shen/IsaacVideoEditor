#include "dji_slo_recovery.h"
#include "performance.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QRunnable>
#include <algorithm>
#include <cmath>

namespace {
bool sameOrChild(const QString &path,const QString &parent) {
    const auto relative=QDir(parent).relativeFilePath(path);
    return relative!=".."&&!relative.startsWith("../")&&!QDir::isAbsolutePath(relative);
}
QString executable(const QString &name) {
#ifdef Q_OS_WIN
    const auto file=name+".exe";
#else
    const auto file=name;
#endif
    const auto bundled=QDir(QCoreApplication::applicationDirPath()).filePath(file);
    if(QFileInfo(bundled).isExecutable())return bundled;
    const auto found=QStandardPaths::findExecutable(name);
    return found.isEmpty()?QStandardPaths::findExecutable(name,{"/opt/homebrew/bin","/usr/local/bin"}):found;
}
double number(const QJsonValue &value) {
    bool ok=false;const double result=value.isString()?value.toString().toDouble(&ok):value.toDouble(-1);
    return (value.isString()&&!ok)||!std::isfinite(result)?-1:result;
}
double frameRate(const QJsonObject &stream) {
    const auto parts=stream["avg_frame_rate"].toString().split('/');
    if(parts.size()!=2)return -1;
    const auto numerator=number(parts[0]),denominator=number(parts[1]);
    return numerator>0&&denominator>0?numerator/denominator:-1;
}
QJsonObject streamOf(const QJsonObject &root,const QString &type) {
    for(const auto &entry:root["streams"].toArray()){auto stream=entry.toObject();if(stream["codec_type"].toString()==type)return stream;}
    return {};
}
bool validVideo(const QJsonObject &stream) {
    const auto codec=stream["codec_name"].toString();
    return (codec=="h264"||codec=="hevc")&&stream["width"].toInt()>0&&stream["height"].toInt()>0&&number(stream["duration"])>0&&number(stream["nb_read_packets"])>0&&frameRate(stream)>0;
}
double rotation(const QJsonObject &stream) {
    for(const auto &data:stream["side_data_list"].toArray())if(data.toObject().contains("rotation"))return number(data.toObject()["rotation"]);
    return 0;
}
}

DjiSloRecovery::DjiSloRecovery(QObject *parent):DjiSloRecovery(executable("ffmpeg"),executable("ffprobe"),parent) {}
DjiSloRecovery::DjiSloRecovery(const QString &ffmpeg,const QString &ffprobe,QObject *parent):QObject(parent),ffmpeg_(ffmpeg),ffprobe_(ffprobe) {
    discovery_.setMaxThreadCount(1);
    deadline_.setSingleShot(true);killDeadline_.setSingleShot(true);
    connect(&deadline_,&QTimer::timeout,this,[this]{timedOut_=true;process_.kill();});
    connect(&killDeadline_,&QTimer::timeout,&process_,&QProcess::kill);
    connect(&process_,&QProcess::readyReadStandardOutput,this,&DjiSloRecovery::readOutput);
    connect(&process_,&QProcess::readyReadStandardError,this,[this]{errors_+=process_.readAllStandardError();if(errors_.size()>8192)errors_=errors_.right(8192);});
    connect(&process_,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,&DjiSloRecovery::processFinished);
    connect(&process_,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error){
        if(running_&&error==QProcess::FailedToStart){deadline_.stop();killDeadline_.stop();if(canceled_)finish(true);else fileFailed("Cannot start FFmpeg/ffprobe. Check the installation. "+process_.errorString());}
    });
}
DjiSloRecovery::~DjiSloRecovery() {
    ++generation_;discovery_.clear();discovery_.waitForDone();
    process_.disconnect(this);deadline_.stop();killDeadline_.stop();
    if(process_.state()!=QProcess::NotRunning){process_.kill();process_.waitForFinished(3000);}
}
bool DjiSloRecovery::reject(const QString &error) {status_=error;emit changed();return false;}
bool DjiSloRecovery::start(const QVariantList &files,const QUrl &folder,int speed,const QUrl &audio,bool matchAudio) {
    if(running_)return false;
    if(files.isEmpty())return reject("Choose at least one DJI SLO video.");
    if(!audio.isEmpty()&&(!audio.isLocalFile()||files.size()!=1))return reject("Companion audio requires exactly one video and a local audio file.");
    QStringList paths;
    for(const auto &file:files){const auto url=file.toUrl();if(!url.isLocalFile()||url.toLocalFile().isEmpty())return reject("Choose local video files.");paths.append(QFileInfo(url.toLocalFile()).absoluteFilePath());}
    return begin(paths,{},folder,speed,audio,matchAudio);
}
bool DjiSloRecovery::startFolder(const QUrl &source,const QUrl &folder,int speed,bool matchAudio) {
    if(running_)return false;
    if(!source.isLocalFile()||!QFileInfo(source.toLocalFile()).isDir())return reject("Choose an existing local source folder.");
    return begin({},QFileInfo(source.toLocalFile()).canonicalFilePath(),folder,speed,{},matchAudio);
}
bool DjiSloRecovery::begin(const QStringList &paths,const QString &sourceRoot,const QUrl &folder,int speed,const QUrl &audio,bool matchAudio) {
    if(speed!=0&&speed!=4&&speed!=8)return reject("Choose Auto, 4× or 8× correction.");
    if(!folder.isLocalFile()||folder.toLocalFile().isEmpty())return reject("Choose a local output folder.");
    if(!QDir().mkpath(folder.toLocalFile()))return reject("Cannot create the output folder.");
    const auto output=QFileInfo(folder.toLocalFile()).canonicalFilePath();
    if(!sourceRoot.isEmpty()&&sameOrChild(sourceRoot,output))return reject("Choose a separate output folder. The output folder must not be the source folder or a folder that contains the source.");
    folder_=output;requestedSpeed_=speed;inputs_.clear();results_.clear();recovered_.clear();sources_.clear();index_=-1;progress_=-1;running_=true;canceled_=false;
    const auto generation=++generation_;const auto selectedAudio=audio.isEmpty()?QString():QFileInfo(audio.toLocalFile()).absoluteFilePath();
    status_="Finding videos and matching audio…";
    discovery_.start(QRunnable::create([this,paths,sourceRoot,output,selectedAudio,matchAudio,speed,generation]{
        QStringList videos=paths;
        if(!sourceRoot.isEmpty()){
            QStringList directories{sourceRoot};
            while(!directories.isEmpty()&&generation==generation_.load()){
                const auto directory=directories.takeLast();
                const auto entries=QDir(directory).entryInfoList(QDir::Files|QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks,QDir::Name);
                for(const auto &info:entries){
                    if(generation!=generation_.load())return;
                    if(sameOrChild(info.absoluteFilePath(),output))continue;
                    if(info.isDir())directories.append(info.absoluteFilePath());
                    else if(info.suffix().compare("mp4",Qt::CaseInsensitive)==0)videos.append(info.absoluteFilePath());
                }
            }
            videos.sort();
        }
        QVector<Input> inputs;QHash<QString,QHash<QString,QStringList>> audioByDirectory;
        for(const auto &path:videos){
            if(generation!=generation_.load())return;
            const QFileInfo video(path);Input input;input.video=path;input.relative=sourceRoot.isEmpty()?video.fileName():QDir(sourceRoot).relativeFilePath(path);input.audio=selectedAudio;
            if(input.audio.isEmpty()&&matchAudio){
                const auto directory=video.absolutePath();
                if(!audioByDirectory.contains(directory)){
                    QHash<QString,QStringList> names;
                    const auto entries=QDir(directory).entryInfoList(QDir::Files|QDir::NoSymLinks,QDir::Name);
                    for(const auto &entry:entries){
                        if(generation!=generation_.load())return;
                        if(QStringList{"aac","wav","m4a","mp3"}.contains(entry.suffix().toLower()))names[entry.completeBaseName().toCaseFolded()].append(entry.absoluteFilePath());
                    }
                    audioByDirectory.insert(directory,names);
                }
                const auto candidates=audioByDirectory.value(directory).value(video.completeBaseName().toCaseFolded());
                if(candidates.size()==1)input.audio=candidates.first();
                else if(candidates.size()>1)input.error="Needs review: multiple same-named companion audio files. Select this video and its audio manually.";
                else input.missingAudio=true;
            }
            if(speed==0&&input.audio.isEmpty()&&input.error.isEmpty())input.error="Needs review: Auto requires matching companion audio. Select audio or choose 4×/8× for video-only recovery.";
            inputs.append(input);
        }
        QMetaObject::invokeMethod(this,[this,inputs=std::move(inputs),generation]{
            if(generation!=generation_.load()||!running_)return;
            inputs_=inputs;progress_=0;queueNext();
        },Qt::QueuedConnection);
    }));
    emit changed();return true;
}
void DjiSloRecovery::queueNext() {
    const auto generation=generation_.load();
    QTimer::singleShot(0,this,[this,generation]{if(generation==generation_.load()&&running_)next();});
}
void DjiSloRecovery::captureSource(const QString &path) {
    const QFileInfo info(path);sources_.insert(path,{info.size(),info.lastModified().toMSecsSinceEpoch()});
}
bool DjiSloRecovery::sourcesUnchanged() const {
    for(auto it=sources_.cbegin();it!=sources_.cend();++it){const QFileInfo info(it.key());if(!info.isFile()||info.size()!=it->first||info.lastModified().toMSecsSinceEpoch()!=it->second)return false;}
    return true;
}
void DjiSloRecovery::next() {
    staging_.reset();sources_.clear();
    if(!running_)return;
    if(canceled_){finish(true);return;}
    if(++index_>=inputs_.size()){finish();return;}
    const auto &inputEntry=inputs_[index_];current_=inputEntry.video;audio_=inputEntry.audio;speed_=requestedSpeed_;
    destination_=QDir(folder_).filePath(inputEntry.relative);progress_=double(index_)/inputs_.size();
    if(!inputEntry.error.isEmpty()){fileFailed(inputEntry.error);return;}
    const QFileInfo input(current_),destination(destination_);
    if(!input.isFile()){fileFailed("The source video is missing.");return;}
    if(input.suffix().compare("mp4",Qt::CaseInsensitive)!=0){fileFailed("Choose an original DJI SLO MP4 video.");return;}
    if(destination.exists()||destination.isSymLink()){fileFailed("The destination already exists. Choose another output folder.");return;}
    if(!audio_.isEmpty()&&!QFileInfo(audio_).isFile()){fileFailed("The companion audio file is missing.");return;}
    auto ancestor=destination.absoluteDir();
    while(!ancestor.exists()&&ancestor.cdUp()){}
    if(!sameOrChild(ancestor.canonicalPath(),folder_)||!QDir().mkpath(destination.absolutePath())||!sameOrChild(QFileInfo(destination.absolutePath()).canonicalFilePath(),folder_)){fileFailed("The output subfolder is unwritable or points outside the output folder.");return;}
    captureSource(current_);if(!audio_.isEmpty())captureSource(audio_);
    staging_=std::make_unique<QTemporaryDir>(destination.absoluteDir().filePath(".isaac-dji-XXXXXX"));
    if(!staging_->isValid()){fileFailed("Cannot write to the output folder.");return;}
    probe(current_,ProbeVideo);
}
void DjiSloRecovery::probe(const QString &path,Stage stage) {
    launch(ffprobe_,{"-v","error","-count_packets","-show_streams","-show_format","-of","json",path},stage,
           (stage==Verify?"Checking recovered video: ":stage==ProbeAudio?"Checking companion audio: ":"Checking video: ")+QFileInfo(current_).fileName());
}
void DjiSloRecovery::launch(const QString &program,const QStringList &args,Stage stage,const QString &status) {
    stage_=stage;output_.clear();errors_.clear();progressBuffer_.clear();timedOut_=false;status_=status;
    if(program.isEmpty()){fileFailed("FFmpeg/ffprobe is unavailable. Check the installation.");return;}
    process_.start(program,args);if(stage!=Recover)deadline_.start(120000);emit changed();
}
void DjiSloRecovery::readOutput() {
    const auto bytes=process_.readAllStandardOutput();
    if(stage_!=Recover){output_+=bytes;if(output_.size()>1024*1024){timedOut_=true;process_.kill();}return;}
    progressBuffer_+=bytes;
    int end;
    while((end=progressBuffer_.indexOf('\n'))>=0){const auto line=progressBuffer_.left(end);progressBuffer_.remove(0,end+1);
        if(line.startsWith("out_time_us=")){bool ok=false;const auto micros=line.mid(12).toDouble(&ok);if(ok&&expectedDuration_>0){progress_=(index_+std::clamp(micros/1000000/expectedDuration_,0.0,.95))/inputs_.size();emit changed();}}
    }
    if(progressBuffer_.size()>4096)progressBuffer_.clear();
}
void DjiSloRecovery::recover() {
    if(!sourcesUnchanged()){fileFailed("A source file changed during recovery. Try again with the original files.");return;}
    QStringList args{"-v","error","-nostdin","-n","-i",current_};
    if(!audio_.isEmpty())args<<"-i"<<audio_;
    args<<"-map"<<"0:v:0";
    if(!audio_.isEmpty())args<<"-map"<<"1:a:0"<<"-c:a"<<"aac"<<"-b:a"<<"256k"<<"-threads:a"<<QString::number(Performance::budget().backgroundThreads)<<"-af"<<"asetpts=PTS-STARTPTS";
    args<<"-map_metadata"<<"0"<<"-c:v"<<"copy"<<"-bsf:v"<<QString("setts=pts=(PTS-STARTPTS)/%1:dts=(DTS-STARTPTS)/%1:duration=DURATION/%1").arg(speed_)
        <<"-movflags"<<"+faststart"<<"-progress"<<"pipe:1"<<"-nostats"<<staging_->filePath("recovered.mp4");
    launch(ffmpeg_,args,Recover,"Recovering: "+QFileInfo(current_).fileName());
}
void DjiSloRecovery::processFinished(int code,QProcess::ExitStatus exitStatus) {
    if(!running_)return;
    deadline_.stop();killDeadline_.stop();readOutput();errors_+=process_.readAllStandardError();errors_=errors_.right(8192);
    if(canceled_){finish(true);return;}
    if(exitStatus!=QProcess::NormalExit||code!=0){fileFailed(timedOut_?"Media inspection timed out or exceeded its output limit.":"FFmpeg/ffprobe failed: "+QString::fromUtf8(errors_).trimmed().left(1200));return;}
    if(stage_==Recover){probe(staging_->filePath("recovered.mp4"),Verify);return;}
    QJsonParseError parseError;const auto document=QJsonDocument::fromJson(output_,&parseError);
    if(parseError.error!=QJsonParseError::NoError||!document.isObject()){fileFailed("Cannot read media information from FFprobe.");return;}
    const auto root=document.object();
    if(stage_==ProbeVideo){
        video_=streamOf(root,"video");
        if(!root["format"].toObject()["format_name"].toString().split(',').contains("mp4")||!validVideo(video_)){fileFailed("This tool requires an H.264 or HEVC DJI SLO MP4 with readable timing.");return;}
        if(!streamOf(root,"audio").isEmpty()){fileFailed("This video contains embedded audio. DJI SLO recovery expects video with optional separate companion audio.");return;}
        expectedDuration_=speed_?number(video_["duration"])/speed_:0;
        if(!audio_.isEmpty())probe(audio_,ProbeAudio);else recover();return;
    }
    if(stage_==ProbeAudio){
        const auto audio=streamOf(root,"audio");const auto duration=number(audio["duration"]);
        if(audio.isEmpty()||duration<=0){fileFailed("Cannot read the companion audio duration.");return;}
        if(requestedSpeed_==0){
            const auto videoDuration=number(video_["duration"]);
            const bool fits4=qAbs(videoDuration/4-duration)<=.2500001,fits8=qAbs(videoDuration/8-duration)<=.2500001;
            if(fits4==fits8){fileFailed(fits4?"Needs review: both 4× and 8× fit this short recording. Choose the speed manually.":"Needs review: neither 4× nor 8× matches the companion audio. Check the audio pairing or choose a manual speed.");return;}
            speed_=fits4?4:8;expectedDuration_=videoDuration/speed_;
        }
        if(qAbs(duration-expectedDuration_)>.2500001){fileFailed(QString("Companion audio is %1 s; corrected video is %2 s. They differ by more than 250 ms. Choose matching audio or recover video only.").arg(duration,0,'f',3).arg(expectedDuration_,0,'f',3));return;}
        recover();return;
    }
    const auto result=streamOf(root,"video");bool matches=validVideo(result)&&number(result["nb_read_packets"])==number(video_["nb_read_packets"])
        &&qAbs(number(result["duration"])-expectedDuration_)<=std::max(.02,1/(frameRate(video_)*speed_))
        &&qAbs(frameRate(result)-frameRate(video_)*speed_)<=.02&&qAbs(rotation(result)-rotation(video_))<.01;
    for(const auto &key:{"codec_name","width","height","pix_fmt","color_space","color_primaries","color_transfer","color_range"})if(result.value(key)!=video_.value(key))matches=false;
    const auto audio=streamOf(root,"audio");
    if(!audio_.isEmpty()&&(audio["codec_name"].toString()!="aac"||qAbs(number(audio["duration"])-expectedDuration_)>.2500001))matches=false;
    if(!matches){fileFailed("Recovered video failed timing, packet count or media validation. No output was published.");return;}
    if(!sourcesUnchanged()){fileFailed("A source file changed during recovery. No output was published.");return;}
    const QFileInfo destination(destination_);
    if(destination.exists()||destination.isSymLink()||!QFile::rename(staging_->filePath("recovered.mp4"),destination_)){fileFailed("Cannot publish the recovered file. The destination may already exist or be unwritable.");return;}
    recovered_.append(QUrl::fromLocalFile(destination_));results_.append(inputs_[index_].relative+QString(" — Recovered at %1×").arg(speed_)+(inputs_[index_].missingAudio?" (no companion found; video only)":""));
    staging_.reset();progress_=double(index_+1)/inputs_.size();emit changed();queueNext();
}
void DjiSloRecovery::fileFailed(const QString &error) {
    staging_.reset();results_.append(inputs_[index_].relative+" — "+error);status_=error;emit changed();queueNext();
}
void DjiSloRecovery::finish(bool canceled) {
    deadline_.stop();killDeadline_.stop();staging_.reset();running_=false;
    const auto failures=results_.size()-recovered_.size();
    status_=canceled?QString("Canceled — %1 recovered file(s) kept.").arg(recovered_.size()):inputs_.isEmpty()?"No MP4 videos found in the selected folder.":QString("Finished — %1 recovered, %2 need review or failed.").arg(recovered_.size()).arg(failures);
    if(!canceled)progress_=1;emit changed();emit finished();
}
void DjiSloRecovery::cancel() {
    if(!running_||canceled_)return;
    canceled_=true;status_="Canceling…";
    ++generation_;discovery_.clear();
    if(process_.state()==QProcess::NotRunning)finish(true);else{process_.terminate();killDeadline_.start(1500);emit changed();}
}
QVariantList DjiSloRecovery::chooseVideos() {
    QVariantList urls;for(const auto &path:QFileDialog::getOpenFileNames(nullptr,"Choose DJI SLO videos",{},"DJI videos (*.mp4 *.MP4)"))urls.append(QUrl::fromLocalFile(path));return urls;
}
QUrl DjiSloRecovery::chooseFolder() {const auto path=QFileDialog::getExistingDirectory(nullptr,"Choose recovery output folder");return path.isEmpty()?QUrl():QUrl::fromLocalFile(path);}
QUrl DjiSloRecovery::chooseSourceFolder() {const auto path=QFileDialog::getExistingDirectory(nullptr,"Choose DJI video source folder");return path.isEmpty()?QUrl():QUrl::fromLocalFile(path);}
QUrl DjiSloRecovery::chooseAudio() {const auto path=QFileDialog::getOpenFileName(nullptr,"Choose companion audio",{},"Audio (*.wav *.WAV *.m4a *.M4A *.aac *.AAC *.mp3 *.MP3);;All files (*)");return path.isEmpty()?QUrl():QUrl::fromLocalFile(path);}
