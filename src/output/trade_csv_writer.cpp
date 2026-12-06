#include <lob/output/trade_csv_writer.hpp>

#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>

namespace lob::output {

TradeCsvWriter::TradeCsvWriter(const std::filesystem::path &path)
    : file_(std::fopen(path.c_str(), "w")) {
    if (!file_)
        throw std::runtime_error("TradeCsvWriter cannot open: " + path.string());

    constexpr std::string_view trade_header =
        "seq,t,aggressive_id,resting_id,price,quantity,aggressive_side\n";
    std::memcpy(buffer_.data(), trade_header.data(), trade_header.size());
    used_ = trade_header.size();
}

TradeCsvWriter::~TradeCsvWriter() {
    print_buffer();
}

void TradeCsvWriter::write_trade(const MarketEvent &event) noexcept {
    const Trade *trade = std::get_if<Trade>(&event.type);
    if (!trade)
        return;

    if (buffer_size - used_ < max_line_size)
        print_buffer();

    char *pos = buffer_.data() + used_;

    append(pos, event.seq.get_value());
    *pos++ = ',';
    append(pos, event.t.get_value());
    *pos++ = ',';
    append(pos, trade->aggressive_order_id.get_value());
    *pos++ = ',';
    append(pos, trade->resting_order_id.get_value());
    *pos++ = ',';
    append(pos, trade->price.get_value());
    *pos++ = ',';
    append(pos, trade->quantity.get_value());
    *pos++ = ',';
    *pos++ = trade->aggressive_side == Side::Buy ? 'B' : 'S';
    *pos++ = '\n';

    used_ = static_cast<std::size_t>(pos - buffer_.data());
}

void TradeCsvWriter::print_buffer() noexcept {
    if (used_ == 0)
        return;

    const std::size_t written = std::fwrite(buffer_.data(), 1, used_, file_.get());
    if (written != used_)
        ++failed_writes_;

    used_ = 0;
}

} // namespace lob::output