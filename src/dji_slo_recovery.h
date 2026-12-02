#pragma once

#include <QObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QJsonObject>
#include <QHash>
#include <QThreadPool>
#include <atomic>
#include <memory>

class DjiSloRecovery : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QStringList results READ results NOTIFY changed)
    Q_PROPERTY(QVariantList recoveredUrls READ recoveredUrls NOTIFY changed)
public:
    explicit DjiSloRecovery(QObject *parent=nullptr);
    DjiSloRecovery(const QString &ffmpeg,const QString &ffprobe,QObject *parent=nullptr);
    ~DjiSloRecovery() override;
    bool running() const {return running_;}
    double progress() const {return progress_;}
    QString status() const {return status_;}
    QStringList results() const {return results_;}
    QVariantList recoveredUrls() const {return recovered_;}
    Q_INVOKABLE bool start(const QVariantList &files,const QUrl &folder,int speed,const QUrl &audio=QUrl(),bool matchAudio=false);
    Q_INVOKABLE bool startFolder(const QUrl &source,const QUrl &folder,int speed=0,bool matchAudio=true);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE QVariantList chooseVideos();
    Q_INVOKABLE QUrl chooseFolder();
    Q_INVOKABLE QUrl chooseSourceFolder();
    Q_INVOKABLE QUrl chooseAudio();
signals:
    void changed();
    void finished();
private:
    struct Input {QString video,audio,relative,error;bool missingAudio=false;};
    enum Stage {ProbeVideo,ProbeAudio,Recover,Verify};
    bool begin(const QStringList &paths,const QString &sourceRoot,const QUrl &folder,int speed,const QUrl &audio,bool matchAudio);
    void queueNext();
    void next();
    void probe(const QString &path,Stage stage);
    void recover();
    void launch(const QString &program,const QStringList &args,Stage stage,const QString &status);
    void readOutput();
    void processFinished(int code,QProcess::ExitStatus exitStatus);
    void fileFailed(const QString &error);
    void finish(bool canceled=false);
    bool reject(const QString &error);
    bool sourcesUnchanged() const;
    void captureSource(const QString &path);
    QString ffmpeg_,ffprobe_,folder_,audio_,current_,destination_,status_;
    QVector<Input> inputs_;
    QStringList results_;
    QVariantList recovered_;
    QHash<QString,QPair<qint64,qint64>> sources_;
    QProcess process_;
    QTimer deadline_,killDeadline_;
    QThreadPool discovery_;
    std::atomic<quint64> generation_{0};
    std::unique_ptr<QTemporaryDir> staging_;
    QByteArray output_,errors_,progressBuffer_;
    QJsonObject video_;
    int requestedSpeed_=4,speed_=4,index_=-1;
    double progress_=0,expectedDuration_=0;
    Stage stage_=ProbeVideo;
    bool running_=false,canceled_=false,timedOut_=false;
};
