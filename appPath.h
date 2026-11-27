#ifndef APPPATH_H
#define APPPATH_H

#include <QString>

class AppPaths {
public:
    bool init(QString* error = nullptr);
    QString dataRoot() const;
    QString configFile() const;
    QString captureDir() const;
    QString recDir() const;

private:
    QString m_dataRoot;
};

#endif  // APPPATH_H
