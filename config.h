#ifndef CONFIG_H
#define CONFIG_H

#include <QMap>
#include <QString>
#include <QtGlobal>

struct ModelConfig {
    QString defaultModel = "Test";
    QString ip = "192.168.10.3";
    QString id = "root";
    QString pw = "root";
    QString transMeth = "tcp";
    QString portNo = "31000";
    QString comPort = "COM1";
    QString rtspUrl = "rtsp://{ip}:554/cam0_0";
};

class Config {
public:
    explicit Config(const QString& filePath);

    bool loadJson(QMap<QString, ModelConfig>& models, QString* error = nullptr) const;
    bool saveJson(QMap<QString, ModelConfig>& models, QString* error = nullptr) const;

private:
    QString m_filePath;
};

#endif // CONFIG_H
