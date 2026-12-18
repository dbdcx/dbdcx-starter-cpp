# /// script
# requires-python = ">=3.10,<3.14"
# dependencies = ["pyarrow==21.0.0"]
# ///
"""Regenerate the checked-in Arrow IPC streams with uv run tests/make_fixtures.py."""

from pathlib import Path

import pyarrow as pa


def write(filename, fields, batches):
    schema = pa.schema(fields)
    with Path(__file__).with_name(filename).open("wb") as file:
        with pa.ipc.new_stream(file, schema) as stream:
            for columns in batches:
                stream.write_batch(pa.record_batch(columns, schema=schema))


# The second batch catches a worker that stops reading after the first.
word = pa.field("word", pa.string())
write("input.arrow", [word], [
    [["Ada", "Grace"]],
    [["Zoë", "", None]],
])
write("hello.arrow", [pa.field("result", pa.string())], [
    [["Hello, Ada!", "Hello, Grace!"]],
    [["Hello, Zoë!", "Hello!", None]],
])
write("words.arrow", [pa.field("word", pa.string(), nullable=False)], [
    [["Ada", "Grace"]],
])
write("word_lengths.arrow", [word, pa.field("length", pa.int64())], [
    [["Ada", "Grace"], [3, 5]],
    [["Zoë", "", None], [3, 0, None]],
])
