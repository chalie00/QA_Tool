#include "config.h"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QUrl>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <wincrypt.h>

#endif

namespace {

bool fail(QString* error, const QString& message) {
    if (error)
        *error = message;
    return false;
}

bool encryptDecrypt(const QByteArray& in, QByteArray& out, bool decrypt, QString* error) {
#ifdef Q_OS_WIN
    if (in.isEmpty() || in.size() > 1024 * 1024) {
        return fail(error, "Account Data Size is not Correct");
    }
    // 암복호화 시 필요한 WinAPI Structor
    DATA_BLOB source{};

    // Data Size
    source.cbData = static_cast<DWORD>(in.size());
    // Data Address
    source.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(in.constData()));
    DATA_BLOB destination{};
    BOOL ok = FALSE;
    if (decrypt) {
        ok = CryptUnprotectData(&source, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &destination);
    } else {
        ok = CryptProtectData(&source, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &destination);
    }
    if (!ok) {
        const DWORD code = GetLastError();
        return fail(
            error,
            QString("Account %1 Fail. Windows Error: %2").arg(decrypt ? "Decrypt" : "Crypt").arg(static_cast<qulonglong>(code)));
    }

    out = QByteArray(reinterpret_cast<const char*>(destination.pbData), static_cast<qsizetype>(destination.cbData));

    // Buffer Clear
    if (destination.pbData) {
        SecureZeroMemory(destination.pbData, destination.cbData);
        LocalFree(destination.pbData);
    }
    return true;
#else
    Q_UNUSED(in);
    Q_UNUSED(out);
    Q_UNUSED(decrypt);
    return fail(error, "This is only for Windows");
#endif
}

bool valiJson(const QString& name, const ModelConfig& model, QString* error) {
    if (name.trimmed().isEmpty())
        return fail(error, "Model name is empty");
    if (model.transMeth != "tcp" && model.transMeth != "serial") {
        return fail(error, name + ": CMD Comm. Method is not Correct");
    }
    if (model.transMeth == "tcp") {
        bool portOk = false;
        const int port = model.portNo.toInt(&portOk);
        if (model.ip.trimmed().isEmpty() || !portOk || port < 1 || port > 65535) {
            return fail(error, name + ":Check the IP/Port");
        }
    }
    if (model.transMeth == "serial" && model.comPort.trimmed().isEmpty()) {
        return fail(error, name + ": Check the Com Port");
    }

    QString urlAdd = model.rtspUrl;
    urlAdd.replace("{ip}", model.ip.trimmed());
    const QUrl url(urlAdd);
    if (!url.isValid() || url.scheme().compare("rtsp", Qt::CaseInsensitive) != 0 || url.host().isEmpty()) {
        return fail(error, name + ": Check the RTSP URL");
    }

    if (!url.userInfo().isEmpty()) {
        return fail(error, name + ":Don't input the ID/PW");
    }

    return true;
}
}  // End of Namespace

Config::Config(const QString& filePath) : m_filePath(filePath) {
}

bool Config::loadJson(QMap<QString, ModelConfig>& models, QString* error) const {
    if (error)
        error->clear();

    QFile file(m_filePath);
    if (!file.exists()) {
        models.clear();
        return true;
    }

    if (!file.open(QIODevice::ReadOnly))
        return fail(error, file.errorString());

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);

    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        return fail(error, "Invalid JSON Format");
    }
    // 최상위 JSON 객체
    const QJsonObject root = doc.object();

    if (root.value("version").toInt(-1) != 1 || !root.value("models").isObject()) {
        return fail(error, "Unsupported file format");
    }

    const QJsonObject objects = root.value("models").toObject();
    QMap<QString, ModelConfig> loaded;

    for (auto item = objects.constBegin(); item != objects.constEnd(); ++item) {
        if (!item.value().isObject())
            return fail(error, item.key() + ": Error model format");

        const QJsonObject object = item.value().toObject();
        if (object.value("credentialsEncoding").toString() != "dpapi-user-v1") {
            return fail(error, item.key() + ": Error Account save format");
        }
        const int port = object.value("portNo").toInt(-1);
        if (port < 1 || port > 65535) {
            return fail(error, item.key() + ": Fail port range");
        }
        const QByteArray encrypted =
            QByteArray::fromBase64(object.value("credentials").toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
        QByteArray plain;
        if (!encryptDecrypt(encrypted, plain, true, error)) {
            return false;
        }

        QJsonParseError credentialsError;
        const QJsonDocument credenDoc = QJsonDocument::fromJson(plain, &credentialsError);
        if (credentialsError.error != QJsonParseError::NoError || !credenDoc.isObject()) {
            return fail(error, item.key() + ": Failed the Decrypt Account");
        }

        const QJsonObject credentials = credenDoc.object();
        if (!credentials.value("id").isString() || !credentials.value("pw").isString()) {
            return fail(error, item.key() + ": Failed ID/PW format");
        }

        ModelConfig model;
        model.ip = object.value("ip").toString();

        model.id = credentials.value("id").toString();
        model.pw = credentials.value("pw").toString();

        model.transMeth = object.value("transMeth").toString();
        model.portNo = QString::number(port);

        model.comPort = object.value("comPort").toString();
        model.rtspUrl = object.value("rtspUrl").toString();

        if (!valiJson(item.key(), model, error)) {
            return false;
        }
        loaded.insert(item.key(), model);
    }
    models = loaded;
    return true;
}

bool Config::saveJson(QMap<QString, ModelConfig>& models, QString* error) const {
    if (error) {
        error->clear();
    }

    QJsonObject modelObjs;
    for (auto item = models.constBegin(); item != models.constEnd(); ++item) {
        const QString& name = item.key();
        const ModelConfig& model = item.value();

        if (!valiJson(name, model, error)) {
            return false;
        }

        QJsonObject credentials;
        credentials["id"] = model.id;
        credentials["pw"] = model.pw;
        const QByteArray plain = QJsonDocument(credentials).toJson(QJsonDocument::Compact);
        QByteArray encrypted;
        if (!encryptDecrypt(plain, encrypted, false, error)) {
            return false;
        }

        QJsonObject obj;
        obj["ip"] = model.ip;
        obj["transMeth"] = model.transMeth;

        bool portOk = false;
        const int port = model.portNo.toInt(&portOk);

        if (!portOk || port < 1 || port > 65535) {
            return fail(error, name + ": Invalid port");
        }
        obj["portNo"] = port;

        obj["comPort"] = model.comPort;
        obj["rtspUrl"] = model.rtspUrl;

        obj["credentialsEncoding"] = "dpapi-user-v1";
        obj["credentials"] = QString::fromLatin1(encrypted.toBase64());

        modelObjs.insert(name, obj);
    }

    QJsonObject root;
    root["version"] = 1;
    root["models"] = modelObjs;

    const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Indented);
    const QString directory = QFileInfo(m_filePath).absolutePath();
    if (!QDir().mkpath(directory)) {
        return fail(error, "Failed to create a folder");
    }

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        return fail(error, file.errorString());
    }

    if (file.write(json) != json.size()) {
        const QString msg = file.errorString();
        file.cancelWriting();

        return fail(error, msg);
    }

    if (!file.commit()) {
        return fail(error, file.errorString());
    }

    return true;
}
