#include "appPath.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryFile>

namespace {

bool fail(QString* error, const QString& msg) {
    if (error)
        *error = msg;
    return false;
}

bool prepareDir(const QString& path, QString* error) {
    if (!QDir().mkpath(path)) {
        return fail(error, QString("Failed to create the folder:\n%1").arg(path));
    }

    const QString tempPath = QDir(path).filePath(".write-test-XXXXXX");
    QTemporaryFile file(tempPath);
    if (!file.open()) {
        return fail(error, QString("Failed to create the file.:\n%1\n%2").arg(path, file.errorString()));
    }

    const QByteArray testData("TestTool");
    if (file.write(testData) != testData.size() || !file.flush()) {
        return fail(error, QString("Failed to write to the file.: \n%1\n%2").arg(path, file.errorString()));
    }

    return true;
}

bool prepareDataRoot(const QString& root, QString* error) {
    const QStringList dirs{root, QDir(root).filePath("Config"), QDir(root).filePath("Captures"),
                           QDir(root).filePath("Recordings")};

    for (const QString& dir : dirs) {
        if (!prepareDir(dir, error))
            return false;
    }
    return true;
}
}  // End of namespace

bool AppPaths::init(QString* error) {
    if (error) {
        error->clear();
    }
    if (!m_dataRoot.isEmpty()) {
        return true;
    }

    const QString installRoot = QDir(QCoreApplication::applicationDirPath()).filePath("Data");
    const QString locallRoot = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);

    if (locallRoot.isEmpty()) {
        return fail(error, QString("Failed to locate the user data path."));
    }

    const QString localConfig = QDir(locallRoot).filePath("Config/models.json");
    if (QFileInfo::exists(localConfig)) {
        if (!prepareDataRoot(locallRoot, error))
            return false;

        m_dataRoot = locallRoot;
        return true;
    }

    QString installErr;
    if (prepareDataRoot(installRoot, &installErr)) {
        m_dataRoot = installRoot;
        return true;
    }

    QString localErr;
    if (prepareDataRoot(locallRoot, &localErr)) {
        m_dataRoot = locallRoot;
        return true;
    }

    return fail(error, QString("No available storage directory./n/n"
                               "installFolder: \n%1\n\n"
                               "UserFolder: \n%2")
                           .arg(installErr, localErr));
}

QString AppPaths::dataRoot() const {
    return m_dataRoot;
}

QString AppPaths::configFile() const {
    if (m_dataRoot.isEmpty())
        return {};
    return QDir(m_dataRoot).filePath("Config/models.json");
}

QString AppPaths::captureDir() const {
    if (m_dataRoot.isEmpty())
        return {};
    return QDir(m_dataRoot).filePath("Captures");
}

QString AppPaths::recDir() const {
    if (m_dataRoot.isEmpty())
        return {};
    return QDir(m_dataRoot).filePath("Recordings");
}
