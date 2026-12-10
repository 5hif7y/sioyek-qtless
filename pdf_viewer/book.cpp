#include "book.h"
#include "utils.h"
#include "document.h"
#include <zlib.h>
#include <fstream>

extern float BOOKMARK_RECT_SIZE;

bool operator==(const DocumentViewState& lhs, const DocumentViewState& rhs)
{
    return (lhs.book_state.offset_x == rhs.book_state.offset_x) &&
        (lhs.book_state.offset_y == rhs.book_state.offset_y) &&
        (lhs.book_state.zoom_level == rhs.book_state.zoom_level) &&
        (lhs.document_path == rhs.document_path);
}

bool operator==(const CachedPageData& lhs, const CachedPageData& rhs) {
    if (lhs.doc != rhs.doc) return false;
    if (lhs.page != rhs.page) return false;
    if (lhs.zoom_level != rhs.zoom_level) return false;
    return true;
}

Portal Portal::with_src_offset(float src_offset)
{
    Portal res = Portal();
    res.src_offset_y = src_offset;
    return res;
}

JsonObject Mark::to_json(std::string doc_checksum) const
{
    JsonObject res;
    res["y_offset"] = y_offset;
    res["symbol"] = symbol;
    add_metadata_to_json(res);
    return res;
}

void Annotation::add_metadata_to_json(JsonObject& obj) const {
    obj["creation_time"] = creation_time;
    obj["modification_time"] = modification_time;
    obj["uuid"] = uuid;
}

void Annotation::load_metadata_from_json(const JsonObject& obj) {
    auto it_ct = obj.find("creation_time");
    if (it_ct != obj.end()) {
        creation_time = it_ct->second.toString();
    }
    auto it_mt = obj.find("modification_time");
    if (it_mt != obj.end()) {
        modification_time = it_mt->second.toString();
    }
    auto it_uuid = obj.find("uuid");
    if (it_uuid != obj.end()) {
        uuid = it_uuid->second.toString();
    }
    else {
        uuid = utf8_encode(new_uuid());
    }
}

std::vector<std::pair<std::string, DbValue>> Annotation::to_tuples() {
    std::vector<std::pair<std::string, DbValue>> res;

    add_to_tuples(res);

    res.push_back({ "uuid", uuid });
    res.push_back({ "creation_time", creation_time });
    res.push_back({ "modification_time", modification_time });

    return res;
}

static time_t parse_datetime_to_time_t(const std::string& str) {
    struct tm tm_info;
    memset(&tm_info, 0, sizeof(tm_info));
    if (!str.empty() && strptime(str.c_str(), "%Y-%m-%d %H:%M:%S", &tm_info) != nullptr) {
        return mktime(&tm_info);
    }
    return 0;
}

static std::string format_time_t_to_datetime(time_t t) {
    struct tm tm_info;
    localtime_r(&t, &tm_info);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm_info);
    return std::string(buf);
}

time_t Annotation::get_creation_datetime() const {
    return parse_datetime_to_time_t(creation_time);
}

time_t Annotation::get_modification_datetime() const {
    return parse_datetime_to_time_t(modification_time);
}

void Annotation::update_creation_time() {
    creation_time = format_time_t_to_datetime(time(nullptr));
    update_modification_time();
}

void Annotation::update_modification_time() {
    modification_time = format_time_t_to_datetime(time(nullptr));
}

void Mark::from_json(const JsonObject& json_object)
{
    y_offset = json_object.at("y_offset").toDouble();
    symbol = static_cast<char>(json_object.at("symbol").toInt());

    load_metadata_from_json(json_object);
}

void Mark::add_to_tuples(std::vector<std::pair<std::string, DbValue>>& tuples) {
    tuples.push_back({ "offset_y", y_offset });
    tuples.push_back({ "symbol", symbol });
}

JsonObject BookMark::to_json(std::string doc_checksum) const
{
    JsonObject res;
    res["y_offset"] = y_offset_;
    res["description"] = utf8_encode(description);
    res["begin_x"] = begin_x;
    res["begin_y"] = begin_y;
    res["end_x"] = end_x;
    res["end_y"] = end_y;

    if (is_freetext()) {
        res["color_red"] = color[0];
        res["color_green"] = color[1];
        res["color_blue"] = color[2];
        res["font_size"] = font_size;
        res["font_face"] = utf8_encode(font_face);
    }

    add_metadata_to_json(res);

    return res;
}

void BookMark::add_to_tuples(std::vector<std::pair<std::string, DbValue>>& tuples) {
    tuples.push_back({ "offset_y", y_offset_ });
    tuples.push_back({ "desc",  description });
    tuples.push_back({ "begin_x",  begin_x });
    tuples.push_back({ "begin_y",  begin_y });
    tuples.push_back({ "end_x",  end_x });
    tuples.push_back({ "end_y",  end_y });
    tuples.push_back({ "color_red", color[0] });
    tuples.push_back({ "color_green", color[1] });
    tuples.push_back({ "color_blue", color[2] });
    tuples.push_back({ "font_size", font_size });
    tuples.push_back({ "font_face", font_face });
}

void BookMark::from_json(const JsonObject& json_object)
{
    y_offset_ = json_object.at("y_offset").toDouble();
    description = utf8_decode(json_object.at("description").toString());
    begin_x = json_object.at("begin_x").toDouble();
    begin_y = json_object.at("begin_y").toDouble();
    end_x = json_object.at("end_x").toDouble();
    end_y = json_object.at("end_y").toDouble();

    if (json_object.contains("color_red")) {
        color[0] = json_object.at("color_red").toDouble();
        color[1] = json_object.at("color_green").toDouble();
        color[2] = json_object.at("color_blue").toDouble();
        font_size = json_object.at("font_size").toDouble();
        font_face = utf8_decode(json_object.at("font_face").toString());
    }

    load_metadata_from_json(json_object);
}

bool BookMark::is_freetext() const {
    return (begin_y > -1) && (end_y > -1);
}

std::optional<char> BookMark::get_type() const{
    if (is_box()) {
        if (description.size() > 1) {
            return description[1];
        }
    }
    return {};
}

bool BookMark::is_box() const {
    if (description.size() > 0) {
        return description[0] == '#';
    }
    return false;
}

bool BookMark::is_marked() const {
    return (begin_y > -1) && (end_y == -1);
}

JsonObject Highlight::to_json(std::string doc_checksum) const
{
    JsonObject res;
    res["selection_begin_x"] = selection_begin.x;
    res["selection_begin_y"] = selection_begin.y;
    res["selection_end_x"] = selection_end.x;
    res["selection_end_y"] = selection_end.y;
    res["description"] = utf8_encode(description);
    res["text_annot"] = utf8_encode(text_annot);
    res["type"] = type;
    add_metadata_to_json(res);
    return res;
}

void Highlight::add_to_tuples(std::vector<std::pair<std::string, DbValue>>& tuples) {
    tuples.push_back({ "begin_x", selection_begin.x });
    tuples.push_back({ "begin_y", selection_begin.y });
    tuples.push_back({ "end_x", selection_end.x });
    tuples.push_back({ "end_y", selection_end.y });
    tuples.push_back({ "desc", description });
    tuples.push_back({ "text_annot", text_annot });
    tuples.push_back({ "type", type });
}

void Highlight::from_json(const JsonObject& json_object)
{
    selection_begin.x = json_object.at("selection_begin_x").toDouble();
    selection_begin.y = json_object.at("selection_begin_y").toDouble();
    selection_end.x = json_object.at("selection_end_x").toDouble();
    selection_end.y = json_object.at("selection_end_y").toDouble();
    description = utf8_decode(json_object.at("description").toString());
    type = static_cast<char>(json_object.at("type").toInt());

    load_metadata_from_json(json_object);
}

JsonObject Portal::to_json(std::string doc_checksum) const
{
    JsonObject res;
    res["src_offset_y"] = src_offset_y;
    res["dst_checksum"] = dst.document_checksum;
    res["dst_offset_x"] = dst.book_state.offset_x;
    res["dst_offset_y"] = dst.book_state.offset_y;
    res["dst_zoom_level"] = dst.book_state.zoom_level;

    if (src_offset_x) {
        res["src_offset_x"] = src_offset_x.value();
    }

    res["same"] = (doc_checksum == dst.document_checksum);
    add_metadata_to_json(res);
    return res;
}

void Portal::from_json(const JsonObject& json_object)
{
    src_offset_y = json_object.at("src_offset_y").toDouble();
    dst.document_checksum = json_object.at("dst_checksum").toString();
    dst.book_state.offset_x = json_object.at("dst_offset_x").toDouble();
    dst.book_state.offset_y = json_object.at("dst_offset_y").toDouble();
    dst.book_state.zoom_level = json_object.at("dst_zoom_level").toDouble();

    if (json_object.contains("src_offset_x")) {
        src_offset_x = json_object.at("src_offset_x").toDouble();
    }

    load_metadata_from_json(json_object);
}

void Portal::add_to_tuples(std::vector<std::pair<std::string, DbValue>>& tuples) {
    tuples.push_back({ "src_offset_y", src_offset_y });
    tuples.push_back({ "dst_document", dst.document_checksum });
    tuples.push_back({ "dst_offset_x", dst.book_state.offset_x });
    tuples.push_back({ "dst_offset_y", dst.book_state.offset_y });
    tuples.push_back({ "dst_zoom_level", dst.book_state.zoom_level });
    if (src_offset_x) {
        tuples.push_back({ "src_offset_x", src_offset_x.value()});
    }

}

bool operator==(const Mark& lhs, const Mark& rhs)
{
    return (lhs.symbol == rhs.symbol) && (lhs.y_offset == rhs.y_offset);
}

bool operator==(const BookMark& lhs, const BookMark& rhs)
{
    return  (lhs.y_offset_ == rhs.y_offset_) && (lhs.description == rhs.description);
}

bool operator==(const fz_point& lhs, const fz_point& rhs) {
    return (lhs.y == rhs.y) && (lhs.x == rhs.x);
}

bool operator==(const Highlight& lhs, const Highlight& rhs)
{
    return  (lhs.selection_begin.x == rhs.selection_begin.x) && (lhs.selection_end.x == rhs.selection_end.x) &&
        (lhs.selection_begin.y == rhs.selection_begin.y) && (lhs.selection_end.y == rhs.selection_end.y);
}

bool operator==(const Portal& lhs, const Portal& rhs)
{
    return  (lhs.src_offset_y == rhs.src_offset_y) && (lhs.dst.document_checksum == rhs.dst.document_checksum);
}

bool are_same(const BookMark& lhs, const BookMark& rhs) {
    return are_same(lhs.begin_x, rhs.begin_x) && are_same(lhs.begin_y, rhs.begin_y) && are_same(lhs.end_x, rhs.end_x) && are_same(lhs.end_y, rhs.end_y);
}

bool are_same(const Highlight& lhs, const Highlight& rhs) {
    return are_same(lhs.selection_begin, rhs.selection_begin) && are_same(lhs.selection_end, rhs.selection_end);
}

bool Portal::is_visible() const {
    return src_offset_x.has_value();
}

AbsoluteRect BookMark::get_rectangle() const{
    if (end_y > -1) {

        return AbsoluteRect(
            AbsoluteDocumentPos{ begin_x, begin_y },
            AbsoluteDocumentPos{ end_x, end_y }
        );
    }
    else {
        return AbsoluteRect(
            AbsoluteDocumentPos{ begin_x - BOOKMARK_RECT_SIZE, begin_y - BOOKMARK_RECT_SIZE },
            AbsoluteDocumentPos{ begin_x + BOOKMARK_RECT_SIZE, begin_y + BOOKMARK_RECT_SIZE }
        );
    }
}

AbsoluteRect Portal::get_rectangle() const{

    return AbsoluteRect(
        AbsoluteDocumentPos{ src_offset_x.value() - BOOKMARK_RECT_SIZE, src_offset_y - BOOKMARK_RECT_SIZE},
        AbsoluteDocumentPos{ src_offset_x.value() + BOOKMARK_RECT_SIZE, src_offset_y + BOOKMARK_RECT_SIZE}
    );
}

float BookMark::get_y_offset() const{
    if (begin_y != -1) return begin_y;
    return y_offset_;
}

AbsoluteDocumentPos BookMark::begin_pos() {
    return AbsoluteDocumentPos{ begin_x, begin_y };
}

AbsoluteDocumentPos BookMark::end_pos() {
    return AbsoluteDocumentPos{ end_x, end_y };
}

AbsoluteRect BookMark::rect() {
    return AbsoluteRect(begin_pos(), end_pos());
}

AbsoluteRect FreehandDrawing::bbox(){
    AbsoluteRect res;
    if (points.size() > 0) {
        res.x0 = points[0].pos.x;
        res.x1 = points[0].pos.x;
        res.y0 = points[0].pos.y;
        res.y1 = points[0].pos.y;
        for (int i = 1; i < points.size(); i++) {
            res.x0 = std::min(points[i].pos.x, res.x0);
            res.x1 = std::max(points[i].pos.x, res.x1);
            res.y0 = std::min(points[i].pos.y, res.y0);
            res.y1 = std::max(points[i].pos.y, res.y1);
        }
    }
    return res;
}

void SearchResult::fill(Document* doc) {
    if (rects.size() == 0) {
        doc->fill_search_result(this);
    }
}

std::string reference_type_string(ReferenceType rt) {
    if (rt == ReferenceType::None) return "none";
    if (rt == ReferenceType::Equation) return "equation";
    if (rt == ReferenceType::Reference) return "reference";
    if (rt == ReferenceType::Abbreviation) return "abbreviation";
    if (rt == ReferenceType::Generic) return "generic";
    if (rt == ReferenceType::Link) return "link";
    return "";
}

static void png_write_u32_be(std::vector<uint8_t>& out, uint32_t v) {
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(v & 0xFF));
}

static void png_write_chunk(std::vector<uint8_t>& out, const char type[4], const uint8_t* data, uint32_t len) {
    png_write_u32_be(out, len);
    size_t type_pos = out.size();
    out.insert(out.end(), type, type + 4);
    if (len > 0 && data) {
        out.insert(out.end(), data, data + len);
    }
    uLong crc = crc32(0L, Z_NULL, 0);
    crc = crc32(crc, out.data() + type_pos, 4 + len);
    png_write_u32_be(out, static_cast<uint32_t>(crc));
}

bool save_rgba_png(const std::string& path, int width, int height, const uint8_t* rgba) {
    if (width <= 0 || height <= 0 || !rgba) return false;
    size_t row_bytes = static_cast<size_t>(width) * 4;
    std::vector<uint8_t> raw(static_cast<size_t>(height) * (row_bytes + 1));
    for (int y = 0; y < height; ++y) {
        size_t dst_off = static_cast<size_t>(y) * (row_bytes + 1);
        raw[dst_off] = 0; // Filter type 0 (None)
        std::memcpy(raw.data() + dst_off + 1, rgba + static_cast<size_t>(y) * row_bytes, row_bytes);
    }

    uLongf comp_len = compressBound(static_cast<uLong>(raw.size()));
    std::vector<uint8_t> comp(comp_len);
    if (compress2(comp.data(), &comp_len, raw.data(), static_cast<uLong>(raw.size()), Z_DEFAULT_COMPRESSION) != Z_OK) {
        return false;
    }

    std::vector<uint8_t> png;
    static const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    png.insert(png.end(), sig, sig + 8);

    std::vector<uint8_t> ihdr;
    png_write_u32_be(ihdr, static_cast<uint32_t>(width));
    png_write_u32_be(ihdr, static_cast<uint32_t>(height));
    ihdr.push_back(8); // bit depth
    ihdr.push_back(6); // RGBA
    ihdr.push_back(0); // compression
    ihdr.push_back(0); // filter
    ihdr.push_back(0); // interlace
    png_write_chunk(png, "IHDR", ihdr.data(), static_cast<uint32_t>(ihdr.size()));
    png_write_chunk(png, "IDAT", comp.data(), static_cast<uint32_t>(comp_len));
    png_write_chunk(png, "IEND", nullptr, 0);

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    return out.good();
}

bool save_raw_pixmap_to_png(const RawPixmap& pm, const std::string& path) {
    return pm.save(path);
}

void draw_raw_pixmap_via_backend(QPainterBackend* backend, const RawPixmap& pm,
                                 float x, float y, float w, float h, float alpha,
                                 int vw, int vh) {
    if (!backend || pm.w <= 0 || pm.h <= 0 ||
        pm.samples.size() < static_cast<size_t>(pm.w) * static_cast<size_t>(pm.h) * 4) {
        return;
    }
    backend->draw_rgba(pm.samples.data(), pm.w, pm.h, x, y, w, h, alpha, vw, vh);
}
