#include <dbdcx/functions.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "greeting.h"

using namespace dbdcx;

namespace {

struct Hello {
    static Future<Description> describe_call(const Metadata&, const HostContext&) {
        co_return co_await Description::scalar(NANOARROW_TYPE_STRING);
    }

    static Future<void> run(const Metadata&, ScalarRunContext& cx) {
        co_await cx.yield_work(ScalarWork::map<evaluate>());
    }

    static Future<Array> evaluate(const Array& batch, Reporter&) {
        if (batch.columns() != 1 || batch.column(0)->storage_type != NANOARROW_TYPE_STRING)
            co_return fail("hello expects one varchar column");

        const auto* names = batch.column(0);
        ArrayBuilder greetings(NANOARROW_TYPE_STRING);
        for (int64_t row = 0; row < batch.length(); ++row) {
            if (ArrowArrayViewIsNull(names, row)) {
                greetings.values().append_null();
                continue;
            }
            auto name = ArrowArrayViewGetStringUnsafe(names, row);
            greetings.values().append(greet({name.data, static_cast<size_t>(name.size_bytes)}));
        }
        co_return co_await greetings.finish();
    }
};

struct Words {
    static std::vector<Field> columns() { return {{"word", NANOARROW_TYPE_STRING, false}}; }

    static Future<Description> describe_call(const Metadata&, const HostContext&) {
        co_return co_await Description::from_fields(columns());
    }

    static WorkGenerator run(const Metadata& metadata, RunContext&) {
        auto text = co_await metadata.string_argument(0);
        // The worker can run in another Wasm instance. Pass its input as bytes.
        co_yield TableWork(emit_words).constant_state(std::move(text)).produces_output();
    }

    static Future<Buffer> emit_words(const Buffer& state, Worker& worker) {
        std::istringstream input{std::string(state.text())};
        ArrayBuilder batch(co_await make_schema(columns()));
        for (std::string word; input >> word;) batch.column(0).append(word);
        auto rows = co_await batch.finish();
        if (rows.length() > 0) co_await worker.emit_rows(rows);
        co_return Buffer();
    }
};

// A pipelined table function can emit a batch as soon as it has read one.
struct WordLengths {
    static std::vector<Field> columns() { return {{"word", NANOARROW_TYPE_STRING}, {"length", NANOARROW_TYPE_INT64}}; }

    static Future<Description> describe_call(const Metadata&, const HostContext&) {
        auto description = co_await Description::from_fields(columns());
        description.inputs = {InputDescriptor::pipelined()};
        co_return description;
    }

    static WorkGenerator run(const Metadata&, RunContext&) {
        co_yield TableWork(measure_words).consumes_input(0).produces_output();
    }

    static Future<Buffer> measure_words(const Buffer&, Worker& worker) {
        while (auto batch = co_await worker.next_input()) {
            if (batch->columns() != 1 || batch->column(0)->storage_type != NANOARROW_TYPE_STRING)
                co_return fail("word_lengths expects a table with one varchar column");

            const auto* words = batch->column(0);
            ArrayBuilder output(co_await make_schema(columns()));
            for (int64_t row = 0; row < batch->length(); ++row) {
                if (ArrowArrayViewIsNull(words, row)) {
                    output.column(0).append_null();
                    output.column(1).append_null();
                    continue;
                }
                auto value = ArrowArrayViewGetStringUnsafe(words, row);
                std::string_view word(value.data, static_cast<size_t>(value.size_bytes));
                output.column(0).append(word);
                // Each UTF-8 code point starts with one non-continuation byte.
                output.column(1).append(
                    std::ranges::count_if(word, [](unsigned char c) { return (c & 0xc0) != 0x80; }));
            }
            co_await worker.emit_rows(co_await output.finish());
        }
        co_return Buffer();
    }
};

}  // namespace

DBDCX_SCALAR("hello", Hello)
DBDCX_TABLE("words", Words)
DBDCX_TABLE("word_lengths", WordLengths)
