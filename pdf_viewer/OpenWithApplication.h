#pragma once

#include "compat.h"
#include <string>
#include <vector>

#include <functional>

class RunGuard;

class OpenWithApplication : public QApplication {
public:
    std::function<void(const QString&)> file_ready;
    RunGuard* run_guard = nullptr;
    int& argc_ref;
    char** argv_ref;
    OpenWithApplication(int& argc, char** argv) : argc_ref(argc), argv_ref(argv) {}

    void set_run_guard(RunGuard* g) { run_guard = g; }

    QStringList arguments() const {
        QStringList res;
        for (int i = 0; i < argc_ref; ++i) {
            res.push_back(QString::fromStdString(argv_ref[i]));
        }
        return res;
    }
    int exec();
};