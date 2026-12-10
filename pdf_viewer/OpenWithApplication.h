#pragma once

#include "compat.h"
#include <string>
#include <vector>

#include <functional>

class OpenWithApplication : public QApplication {
public:
    std::function<void(const QString&)> file_ready;
    int& argc_ref;
    char** argv_ref;
    OpenWithApplication(int& argc, char** argv) : argc_ref(argc), argv_ref(argv) {}

    QStringList arguments() const {
        QStringList res;
        for (int i = 0; i < argc_ref; ++i) {
            res.push_back(QString::fromStdString(argv_ref[i]));
        }
        return res;
    }
    int exec();
};