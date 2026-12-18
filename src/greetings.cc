#include <dbdcx/functions.h>

#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "greeting.h"

using namespace dbdcx;

namespace {

struct Hello : ScalarFunction {
    static Future<Description> describe_call(const Metadata&, const HostContext&) {
        co_return co_await Description::scalar(NANOARROW_TYPE_STRING);
    }

    static Future<Hello> prepare_evaluator(const Metadata&, const Buffer&, const HostContext&) { co_return Hello(); }

    Future<Array> evaluate(const Array& batch, Reporter&) {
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

    static TaskGenerator run(const Metadata& metadata, Scheduler&) {
        auto text = co_await metadata.string_argument(0);
        // The worker can run in another Wasm instance. Pass its input as bytes.
        co_yield Task(emit_words).constant_state(std::move(text)).produces_output();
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

}  // namespace

DBDCX_SCALAR("hello", Hello)
DBDCX_TABLE("words", Words)
