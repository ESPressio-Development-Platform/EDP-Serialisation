# Read selected positional CBOR fields

Include the optional ESPressio_Serialisation_PositionalCborReader.hpp header. PositionalCborReader<MaximumDepth> borrows one contiguous immutable input. The default maximum depth is one array, including the root. The reader stores one remaining-item byte per configured level. Each array can contain up to 255 items.

For a schema containing a numeric identifier and two raw bytes, the canonical CBOR is 82 07 42 AB CD. Validate each field and exact end before using the resulting values.

```cpp
#include <ESPressio_Serialisation_PositionalCborReader.hpp>

bool ReadPair(std::span<const std::byte> input, std::uint64_t& identifier,
              std::span<const std::byte>& payload) {
    ESPressio::Serialisation::PositionalCborReader<> reader(input, 2);
    std::uint64_t id{};
    std::span<const std::byte> bytes;
    if (!reader.ReadUnsigned(id, 1, 255) || !reader.ReadBytes(2, bytes) ||
        !reader.Finish()) return false;
    identifier = id;
    payload = bytes;
    return true;
}
```

ReadUnsigned accepts inclusive bounds. ReadBytes validates exact length and returns a view into the original input. ReadArray checks a nested array's exact arity and configured depth; read its fields in wire order. Completed nested arrays unwind automatically. Finish requires all declared items and exact end-of-input. Status preserves the first failure. A failed field operation preserves its own output. Earlier successful observations are provisional until Finish succeeds. The input must remain immutable and alive for every use of its views. The regular typed Deserialise<Cbor> operation remains suitable when the caller requires an owned object.

The one-argument constructor supports kind-first dispatch. It reads a root array of at most 255 fields. Read the kind, select its exact schema, consume that schema's fields and require Finish. Too few fields fail on read. Excess fields fail at Finish.
