#pragma once

#include "serialisation/Operations.hpp"

namespace ESPressio::Serialisation {
    /// Read one schema-directed definite CBOR array over immutable caller storage.
    /// One byte of remaining-item state per configured nesting level (root included).
    /// Borrowed byte strings remain valid only while the original input stays alive.
    template<std::uint8_t TMaximumDepth = 1U>
    class PositionalCborReader final {
        static_assert(TMaximumDepth > 0U);
        Detail::CborInputCursor cursor_;
        std::array<std::uint8_t, TMaximumDepth> remaining_{};
        std::uint8_t depth_{};
        DeserialisationStatus status_{DeserialisationStatus::Succeeded};

        bool Fail(DeserialisationStatus status) noexcept {
            if (status_ == DeserialisationStatus::Succeeded) status_ = status;
            return false;
        }

        bool ReadHead(std::uint8_t major, std::uint64_t& argument) noexcept {
            Detail::CborHead head{};
            Diagnostic diagnostic{};
            const auto decoded = Detail::ReadCborHead(cursor_, head, diagnostic);
            if (decoded != Detail::CborDecodingStatus::Succeeded)
                return Fail(Detail::ToDeserialisationStatus(decoded));
            if (head.MajorType != major) return Fail(DeserialisationStatus::TypeMismatch);
            argument = head.Argument;
            return true;
        }

        bool TakeItem() noexcept {
            if (status_ != DeserialisationStatus::Succeeded) return false;
            while (depth_ && !remaining_[depth_ - 1U]) --depth_;
            if (!depth_) return Fail(DeserialisationStatus::InvalidArgument);
            --remaining_[depth_ - 1U];
            return true;
        }

        bool BeginArray(std::size_t count, bool exact = true) noexcept {
            if (depth_ == TMaximumDepth || count > UINT8_MAX)
                return Fail(DeserialisationStatus::ResourceLimitExceeded);
            std::uint64_t actual{};
            if (!ReadHead(4U, actual)) return false;
            if (actual > UINT8_MAX) return Fail(DeserialisationStatus::ResourceLimitExceeded);
            if (exact && actual != count) return Fail(DeserialisationStatus::TypeMismatch);
            remaining_[depth_++] = static_cast<std::uint8_t>(actual);
            return true;
        }

    public:
        /// Open a root whose first field selects the schema. Finish and each typed
        /// read jointly enforce that schema's full number of positions.
        explicit PositionalCborReader(std::span<const std::byte> input) noexcept
            : cursor_(reinterpret_cast<const std::uint8_t*>(input.data()), input.size()) {
            BeginArray(0U, false);
        }

        /// Require the exact declared arity of the root. Inspect Status or Finish for failures.
        PositionalCborReader(std::span<const std::byte> input, std::size_t rootArity) noexcept
            : cursor_(reinterpret_cast<const std::uint8_t*>(input.data()), input.size()) {
            BeginArray(rootArity);
        }

        /// Enter one nested array of the supplied exact arity (zero through 255).
        [[nodiscard]] bool ReadArray(std::size_t arity) noexcept {
            return TakeItem() && BeginArray(arity);
        }

        /// Read one canonical unsigned integer within inclusive bounds. Failure preserves output.
        [[nodiscard]] bool ReadUnsigned(std::uint64_t& output, std::uint64_t minimum = 0,
                                       std::uint64_t maximum = UINT64_MAX) noexcept {
            if (minimum > maximum) return Fail(DeserialisationStatus::InvalidArgument);
            std::uint64_t value{};
            if (!TakeItem() || !ReadHead(0U, value)) return false;
            if (value < minimum || value > maximum) return Fail(DeserialisationStatus::NumericOutOfRange);
            output = value;
            return true;
        }

        /// Borrow a byte string of exactly the required length. Failure preserves output.
        [[nodiscard]] bool ReadBytes(std::size_t length, std::span<const std::byte>& output) noexcept {
            std::uint64_t actual{};
            if (!TakeItem() || !ReadHead(2U, actual)) return false;
            if (actual != length) return Fail(DeserialisationStatus::TypeMismatch);
            if (length > cursor_.Remaining()) return Fail(DeserialisationStatus::MalformedRepresentation);
            output = {reinterpret_cast<const std::byte*>(cursor_.CurrentData()), length};
            cursor_.Advance(length);
            return true;
        }

        /// Require every declared item and exact end of input before accepting any observations.
        [[nodiscard]] bool Finish() noexcept {
            if (status_ != DeserialisationStatus::Succeeded) return false;
            while (depth_ && !remaining_[depth_ - 1U]) --depth_;
            if (depth_) return Fail(DeserialisationStatus::MalformedRepresentation);
            if (!cursor_.IsAtEnd()) return Fail(DeserialisationStatus::TrailingData);
            return true;
        }

        /// First failure is sticky. Successful intermediate reads require a final Finish.
        [[nodiscard]] DeserialisationStatus Status() const noexcept { return status_; }
    };
}
