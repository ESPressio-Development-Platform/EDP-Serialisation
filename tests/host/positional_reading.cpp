#include <ESPressio_Serialisation_PositionalCborReader.hpp>
#include <cassert>

using namespace ESPressio::Serialisation;
int main() {
    using B = std::byte;
    std::uint64_t n = 77;
    std::span<const B> view;
    const B data[]{B{0x83},B{0x82},B{0x18},B{24},B{0x42},B{1},B{2},B{0x80},B{7}};
    PositionalCborReader<2> read(data,3);
    assert(read.ReadArray(2) && read.ReadUnsigned(n,24,24) && n==24);
    assert(read.ReadBytes(2,view) && view.data()==data+5 && view.size()==2);
    assert(read.ReadArray(0) && read.ReadUnsigned(n) && n==7 && read.Finish());
    for(std::size_t len=0;len<sizeof(data);++len) {
        PositionalCborReader<2> shortRead{std::span(data).first(len),3};
        assert(!(shortRead.ReadArray(2) && shortRead.ReadUnsigned(n) && shortRead.ReadBytes(2,view) &&
                 shortRead.ReadArray(0) && shortRead.ReadUnsigned(n) && shortRead.Finish()));
    }
    const B noncanonical[]{B{0x81},B{0x18},B{0x17}};
    n=77;
    PositionalCborReader<> bad(noncanonical,1);
    assert(!bad.ReadUnsigned(n) && n==77 && !bad.Finish());
    const B indefinite[]{B{0x9f}};
    assert(!PositionalCborReader<>(indefinite,0).Finish());
    const B tooMany[]{B{0x99},B{0x01},B{0}};
    assert(PositionalCborReader<>(tooMany).Status()==DeserialisationStatus::ResourceLimitExceeded);
    const B dispatch[]{B{0x82},B{1},B{2}};
    PositionalCborReader<> incomplete(dispatch);
    assert(incomplete.ReadUnsigned(n,1,1) && !incomplete.Finish());
    PositionalCborReader<> complete(dispatch);
    assert(complete.ReadUnsigned(n,1,1) && complete.ReadUnsigned(n,2,2) && complete.Finish());
    n=77;
    const B trailing[]{B{0x80},B{0}};
    PositionalCborReader<> extra(trailing,0);
    assert(!extra.Finish() && extra.Status()==DeserialisationStatus::TrailingData);
    PositionalCborReader<> shallow(data,3);
    assert(!shallow.ReadArray(2) && shallow.Status()==DeserialisationStatus::ResourceLimitExceeded);
    PositionalCborReader<> arity(data,256);
    assert(arity.Status()==DeserialisationStatus::ResourceLimitExceeded);
    const B bounded[]{B{0x81},B{0x17}};
    PositionalCborReader<> outOfRange(bounded,1);
    assert(!outOfRange.ReadUnsigned(n,0,22) && n==77);
    PositionalCborReader<> wrongType(bounded,1);
    const auto previous=view;
    assert(!wrongType.ReadBytes(0,view) && view.data()==previous.data());
    assert(wrongType.Status()==DeserialisationStatus::TypeMismatch);
}
