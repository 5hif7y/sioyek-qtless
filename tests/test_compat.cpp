#include "compat.h"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

// Lightweight test stubs for external symbols referenced by compat.h
bool save_raw_pixmap_to_png(const RawPixmap&, const std::string&) { return true; }
void draw_raw_pixmap_via_backend(QPainterBackend*, const RawPixmap&, float, float, float, float, float, int, int) {}
void sioyek_http_start_async(QNetworkAccessManager* mgr, QNetworkReply* reply,
                             const std::string&, const QNetworkRequest&, const std::string&) {
    QNetworkAccessManager::enqueue_completed(mgr, reply, "mock-ok", "application/json", 200);
}

namespace {
struct TrackedObj : public QObject {
    bool* destroyed;
    explicit TrackedObj(bool* d) : destroyed(d) {}
    ~TrackedObj() override { *destroyed = true; }
};

struct FakeRenderer {
    std::function<void()> render_advance;
};

struct FakeWidget : public QWidget {
    int ticks_lambda = 0;
    int ticks_method = 0;
    int renders = 0;
    void on_tick() { ticks_method++; }
    void on_render() { renders++; }
};

struct MockPainterBackend : public QPainterBackend {
    int rects = 0;
    int texts = 0;
    int images = 0;
    std::wstring last_text;
    void draw_rect(float, float, float, float, float, float, float, float, int, int) override { rects++; }
    void draw_text(const std::wstring& t, float, float, float, float, float, float, int, int) override {
        texts++;
        last_text = t;
    }
    void draw_rgba(const uint8_t*, int, int, float, float, float, float, float, int, int) override { images++; }
    float measure_text(const std::wstring& t) override { return static_cast<float>(t.size()) * 10.0f; }
    int font_height() const override { return 18; }
    int font_ascent() const override { return 14; }
};

void test_widget_state() {
    QWidget parent;
    QWidget w(&parent);
    assert(w.parentWidget() == &parent);
    assert(w.isVisible());
    w.hide();
    assert(!w.isVisible());
    assert(w.needs_repaint);
    w.needs_repaint = false;
    w.show();
    assert(w.isVisible() && w.needs_repaint);
    w.focused = false;
    assert(!w.hasFocus());
    w.setFocus();
    assert(w.hasFocus());
}

void test_connect_and_timers() {
    FakeWidget w;
    QTimer t1, t2, t3;
    QObject::connect(&t1, &QTimer::timeout, &w, [&w]() { w.ticks_lambda++; });
    QObject::connect(&t2, &QTimer::timeout, &w, &FakeWidget::on_tick);
    QObject::connect(&t3, &QTimer::timeout, [&w]() { w.ticks_lambda += 10; });
    t1.setInterval(0); t1.start();
    t2.setInterval(0); t2.start();
    t3.setInterval(0); t3.start();
    QTimer::process_all_timers();
    assert(w.ticks_lambda == 11);
    assert(w.ticks_method == 1);

    FakeRenderer r;
    QObject::connect(&r, &FakeRenderer::render_advance, &w, &FakeWidget::on_render);
    r.render_advance();
    assert(w.renders == 1);

    // Async singleShot does not fire synchronously when ms > 0
    bool fired = false;
    QTimer::singleShot(100, [&]() { fired = true; });
    assert(!fired);
}

void test_invoke_method() {
    QMetaObject::set_main_thread();
    int v = 0;
    QMetaObject::invokeMethod(static_cast<QObject*>(nullptr), [&]() { v += 10; });
    assert(v == 10);
    std::thread th([&]() {
        QMetaObject::invokeMethod(static_cast<QObject*>(nullptr), [&]() { v += 7; });
    });
    th.join();
    assert(v == 10);
    QMetaObject::process_pending_invocations();
    assert(v == 17);
}

void test_string_arg_and_regex() {
    assert(QString("size %1 %2").arg(1280).arg(720).toStdString() == "size 1280 720");
    assert(QString("%1:%2:%3").arg(QString("%2.tex"), "42", "7").toStdString() == "%2.tex:42:7");
    assert(QString("%2-%1-%10-%1").arg("A", "B", "C").toStdString() == "B-A-C-A");
    auto parts = QString("a,b;c").split(QRegularExpression("[,;]"));
    assert(parts.size() == 3 && parts[0].toStdString() == "a" && parts[2].toStdString() == "c");
}

void test_deferred_delete() {
    bool d1 = false;
    auto* o1 = new TrackedObj(&d1);
    o1->deleteLater();
    o1->deleteLater();
    assert(!d1);
    QObject::process_deferred_deletes();
    assert(d1);

    bool d2 = false;
    auto* o2 = new TrackedObj(&d2);
    o2->deleteLater();
    delete o2;
    assert(d2);
    QObject::process_deferred_deletes();
}

void test_cli_parser() {
    auto* p = get_command_line_parser();
    QStringList a1;
    a1 << "sioyek" << "--new-window" << "paper.pdf";
    assert(p->parse(a1));
    assert(p->isSet("new-window"));
    assert(p->positionalArguments().size() == 1);
    assert(p->positionalArguments()[0].toStdString() == "paper.pdf");

    QStringList a2;
    a2 << "sioyek" << "--page" << "42" << "--nofocus" << "--zoom=1.5" << "--" << "-doc.pdf";
    assert(p->parse(a2));
    assert(p->value("page").toStdString() == "42");
    assert(p->isSet("nofocus"));
    assert(p->value("zoom").toStdString() == "1.5");
    assert(p->positionalArguments().size() == 1);
    assert(p->positionalArguments()[0].toStdString() == "-doc.pdf");
    assert(p->helpText().toStdString().find("--new-window") != std::string::npos);
    delete p;
}

void test_file_dir_datetime() {
    const std::string tmp = "/tmp/sioyek_ctest_io.txt";
    QFile fw(QString::fromStdString(tmp));
    assert(fw.open(QFile::WriteOnly));
    fw.write("part1_");
    fw.write("part2");
    fw.close();

    QFile fr(QString::fromStdString(tmp));
    assert(fr.open(QFile::ReadOnly | QFile::Text));
    assert(fr.readAll() == "part1_part2");
    std::filesystem::remove(tmp);

    QFile fbad("/nonexistent_dir_ctest_xyz/a.txt");
    assert(!fbad.open(QFile::WriteOnly));

    QDateTime t1(1700000000123LL);
    QDateTime t2(1700000009456LL);
    assert(t1.toString().toStdString() < t2.toString().toStdString());
    assert(QDateTime::fromString(t1.toString()).ms == t1.ms);
}

void test_process_and_inotify() {
    auto parts = QProcess::splitCommand(QString("nvim --remote \"my file.tex\" +12"));
    assert(parts.size() == 4 && parts[2].toStdString() == "my file.tex");

    const std::string marker = "/tmp/sioyek_ctest_proc.ok";
    std::filesystem::remove(marker);
    QStringList ok_args;
    ok_args << QString::fromStdString(marker);
    assert(QProcess::startDetached("touch", ok_args));
    for (int i = 0; i < 40 && !std::filesystem::exists(marker); ++i) usleep(25000);
    assert(std::filesystem::exists(marker));
    std::filesystem::remove(marker);

    // Nonexistent binary MUST return false via O_CLOEXEC error pipe
    assert(!QProcess::startDetached("nonexistent_sioyek_test_binary_xyz_999", {}));

    const std::string watched = "/tmp/sioyek_ctest_watch.cfg";
    { std::ofstream f(watched); f << "a\n"; }
    QFileSystemWatcher watcher;
    int changes = 0;
    QObject::connect(&watcher, &QFileSystemWatcher::fileChanged, [&]() { changes++; });
    watcher.addPath(QString::fromStdString(watched));
    { std::ofstream f(watched, std::ios::app); f << "b\n"; }
    QFileSystemWatcher::poll_all();
    assert(changes >= 1);
    std::filesystem::remove(watched);
}

void test_models_and_proxy() {
    auto* tbl = create_table_model({ L"alpha", L"beta", L"gamma" }, { L"1", L"2", L"3" });
    assert(tbl->rowCount() == 3 && tbl->columnCount() == 2);

    QSortFilterProxyModel proxy;
    proxy.setSourceModel(tbl);
    proxy.setFilterFixedString("gam");
    assert(proxy.rowCount() == 1);
    assert(proxy.mapToSource(proxy.index(0, 0)).row() == 2);

    QStandardItemModel tree;
    auto* ch = new QStandardItem("Chapter 1");
    ch->setData(7);
    assert(ch->text().toStdString() == "Chapter 1");
    auto* sec = new QStandardItem("Eigenvalues");
    ch->appendRow(sec);
    tree.appendRow(ch);

    QSortFilterProxyModel tproxy;
    tproxy.setRecursiveFilteringEnabled(true);
    tproxy.setSourceModel(&tree);
    tproxy.setFilterFixedString("eigen");
    assert(tproxy.rowCount() == 1);
    assert(tproxy.rowCount(tproxy.index(0, 0)) == 1);
    delete tbl;
}

void test_painter_and_input_and_network() {
    MockPainterBackend mb;
    QPainter::set_active_backend(&mb, 1024, 768, 1.0f);
    QPainter p;
    p.setPen(QColor(255, 255, 255, 255));
    p.save();
    p.setBackgroundMode(Qt::OpaqueMode);
    p.setBackground(QColor(0, 0, 0, 200));
    p.drawText(10, 20, QString("Tag"));
    p.restore();
    assert(mb.rects == 1 && mb.texts == 1 && mb.last_text == L"Tag");

    QImage img(4, 4);
    p.drawImage(0, 0, img);
    assert(mb.images == 1);
    QPainter::set_active_backend(nullptr, 0, 0, 1.0f);

    QWheelEvent we(0, 120, 10, 20, QModifierFlags(Qt::ControlModifier));
    assert(we.pointingDevice()->pointerType() == QPointingDevice::PointerType::Generic);
    assert((we.modifiers() & Qt::ControlModifier) != 0);

    QNetworkAccessManager mgr;
    bool got_reply = false;
    QObject::connect(&mgr, &QNetworkAccessManager::finished, [&](QNetworkReply* r) {
        assert(r->readAll().toStdString() == "mock-ok");
        assert(r->header(QNetworkRequest::ContentTypeHeader).toString().toStdString() == "application/json");
        got_reply = true;
        r->deleteLater();
    });
    QNetworkRequest req;
    req.setUrl(QUrl(QString("https://example.invalid/test")));
    mgr.get(req);
    QNetworkAccessManager::poll_all();
    assert(got_reply);
    QObject::process_deferred_deletes();
}
} // namespace

int main() {
    test_widget_state();
    test_connect_and_timers();
    test_invoke_method();
    test_string_arg_and_regex();
    test_deferred_delete();
    test_cli_parser();
    test_file_dir_datetime();
    test_process_and_inotify();
    test_models_and_proxy();
    test_painter_and_input_and_network();
    std::cout << "ALL test_compat ASSERTIONS PASSED\n";
    return 0;
}
