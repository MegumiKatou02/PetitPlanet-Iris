#pragma once
#include <cstddef>
#include <cstdint>
// Derived offline from method table RVA 0x285B400 and .pdata ranges.
namespace gm { namespace fish_profile {
struct Entry { unsigned token, rva, size, hash; };
inline bool Matches(const Entry& entry,const unsigned char* code,size_t length) {
    if(!code||length!=entry.size) return false;
    uint32_t hash=2166136261u;
    for(size_t i=0;i<length;++i) hash=(hash^code[i])*16777619u;
    return hash==entry.hash;
}
inline constexpr Entry AutoNode{0x6019359,0xc56df10,194,0x4f98f841};
inline constexpr Entry AutoGetter{0x60339de,0xa1d3de0,269,0x9e3fad9e};
inline constexpr Entry RealCatch{0x60339e3,0xa1d42d0,1898,0x6a59ec60};
inline constexpr Entry CatchReply{0x60339f7,0xa1d5870,918,0xeef28265};
inline constexpr Entry SetBoolOutput{0x0,0xed0f2e0,177,0xcd02d271};
inline constexpr Entry DragTick{0x601e20b,0xcc86860,5467,0xdd1867c6};
inline constexpr Entry DragSuccess{0x601e1eb,0xcc84f70,444,0xa1d4d2c5};
inline constexpr Entry DragActivate{0x601e1f6,0xcc89ab0,557,0xc5e9da6c};
inline constexpr Entry DragAuthorityTick{0x601e20c,0xcc8d870,754,0x5ad30831};
inline constexpr Entry DragNodeSuccess{0x6014a92,0xbe35580,181,0x23be5c4d};
inline constexpr Entry SetAudioRtpc{0x6004972,0x9ae8700,363,0x891a84a0};
inline constexpr Entry PickupRequest{0x60052c8,0xa5b7d20,479,0xdf32dd7a};
inline constexpr Entry PickupPreCheck{0x60273d8,0x8af22d0,196,0x3f7de4b8};
inline constexpr Entry FlowerInfo{0x6017a06,0xc2feed0,196,0xe25c37ef};
inline constexpr Entry PickSubEntity{0x6019ad7,0xc607d50,951,0x159ca24d};
inline constexpr Entry PlayAttackRequest{0x600529f,0xa5b16f0,552,0x925a62af};
inline constexpr Entry ShakeReply{0x602fddb,0x9b4a110,253,0x492982a1};
inline constexpr Entry CatchByNet{0x602f135,0x9907330,2414,0xa6365570};
inline constexpr Entry BeachCatchable{0x602f478,0x99774b0,262,0x5aebb9d3};
inline constexpr Entry HoldingTool{0x602ff71,0x9b887a0,324,0xb4e4d2b};
inline constexpr Entry ToolMake{0x602ff73,0x9b888f0,304,0x642d5216};
inline constexpr Entry RemoveCreature{0x602f469,0x9974a10,843,0xde10e052};
inline constexpr Entry SeaHunting{0x602fdc8,0x9b46b70,806,0x8920a229};
inline constexpr Entry SeaHuntingReply{0x602fdca,0x9b46eb0,130,0x32439b72};
inline constexpr Entry ShakeCall{0x602fdd5,0x9b490e0,2546,0x36e50a2a};
inline constexpr Entry FarmingBlacklist{0x600d6a1,0xb2ff0e0,468,0x2890bd4d};
inline constexpr Entry AssistStamina{0x602f0ec,0x98fd070,305,0xa48916a9};
inline constexpr Entry AssistToolConfigs{0x602734b,0x8ae3420,313,0x84bc80f3};
inline constexpr Entry AssistToolMake{0x602ff79,0x9b893d0,545,0xee899f41};
inline constexpr Entry AssistEquip{0x602ffb2,0x9b8e520,570,0xaae82b74};
inline constexpr Entry AssistControl{0x602f335,0x99530f0,397,0xf4607f34};
inline constexpr Entry AssistButtons{0x602f336,0x9953280,398,0x5eafdd88};
inline constexpr Entry FoodSlots{0x601bd0c,0xc8ac820,304,0xe1531c8};
inline constexpr Entry FoodSlotGuid{0x601bd07,0xc8ac1f0,325,0x41665c32};
inline constexpr Entry FoodItem{0x602735c,0x8ae4950,316,0x94781b1};
inline constexpr Entry FoodEat{0x6027313,0x8adf0a0,316,0x9311e9c7};
inline constexpr Entry FoodPacketEat{0x6024b81,0x877aa10,433,0xae7ecf90};
inline constexpr Entry FoodSlotCleanup{0x6031156,0x9d550d0,1180,0x2d68f23c};
}}
