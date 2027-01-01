struct AutoDropBindings {
    Ptr multi{},bag{},drop{},guid{},count{},config{},equipped{},itemClass{},loot{},lootType{},lootInvalid{},dropped{};
    Ptr listClass{},listCount{},listItem{},lootClass{};
    size_t lockOffset{};
    Ptr typedBag{};
    int temporaryType{},momentaryType{};
    std::vector<int> recoverableReasons;
} dropApi;
DropPending dropPending;
DropInterval dropInterval;
DropRelocation<Vec3> dropRelocation;
bool AutoDropRelocating() { return autoDropEnabled&&(dropRelocation.active||dropRelocation.next); }
uint64_t dropPlayer{},dropHeartbeat{},dropNext{};
uint32_t dropSerial{};
uintptr_t dropScene{};
bool dropMultiplayer{};
unsigned dropObserved{};
std::array<unsigned,3> dropSourceCounts{};
uint64_t dropInventoryLog{};
bool DropEnum(Ptr cls,const char* name,const char* type,int& value) {
    if(!cls||!collectApi.fieldFlags||!collectApi.staticGet) return false;
    Ptr it{},found{};
    while(Ptr field=api.fields(cls,&it)) if(metadata::Same(api.fieldName(field),name)) {
        if(found||!(collectApi.fieldFlags(field)&0x40)||
            !metadata::Same(api.typeName(api.fieldType(field)),type)) return false;
        found=field;
    }
    if(!found) return false;
    collectApi.staticGet(found,&value); return true;
}
bool DropBagEnum(Ptr cls,const char* name,int& value) { return DropEnum(cls,name,"Proto.BackPackType",value); }
bool InitAutoDrop(Ptr game) {
    Log("[AUTO-DROP] v4 binding requested by user");
    Ptr common=FindImage("Assembly-Common.dll");
    Ptr packet=metadata::Class(api,game,"miHoYo.HYG.LuaBridge","CsPacketModuleUtil");
    // There are two classes named Player: the gameplay class and a nested timer.
    Ptr player=metadata::Class(api,game,"","Player",OBFS("IsInMultiplayerMode"));
    Ptr pick=metadata::Class(api,game,"","Pick",OBFS("IsEntityDroppedByPlayer"));
    dropApi.multi=metadata::Method(api,player,OBFS("IsInMultiplayerMode"),true,"System.Boolean",{});
    dropApi.bag=metadata::Method(api,packet,OBFS("GeTemporaryBagItems"),true,"HYGProtoTool.ProtoList<Proto.Item>",{});
    dropApi.typedBag=metadata::Method(api,packet,OBFS("GetItemsByBackPackType"),true,"System.Collections.Generic.List<Proto.Item>",{"Proto.BackPackType"});
    Ptr bagType=metadata::Class(api,common,"Proto","BackPackType");
    if(!dropApi.typedBag||!DropBagEnum(bagType,"Temporary",dropApi.temporaryType)||
        !DropBagEnum(bagType,"Momentary",dropApi.momentaryType)||dropApi.temporaryType<=0||dropApi.momentaryType<=0||dropApi.temporaryType==dropApi.momentaryType) {
        Log("[AUTO-DROP] v3 unavailable: dedicated backup bag types"); return false;
    }
    dropApi.drop=metadata::Method(api,packet,OBFS("DropItem"),true,"System.Boolean",{"Proto.Item","System.UInt32","System.UInt32","miHoYo.HYG.PacketModule.PlaceFailureReason&"});
    dropApi.dropped=metadata::Method(api,pick,OBFS("IsEntityDroppedByPlayer"),true,"System.Boolean",{"System.UInt64"});
    if(!dropApi.multi||!dropApi.bag||!dropApi.drop||!dropApi.dropped) {
        Log("[AUTO-DROP] v2 unavailable: multiplayer/bag/drop method signature"); return false;
    }
    dropApi.itemClass=metadata::Class(api,common,"Proto","Item");
    dropApi.guid=metadata::Property(api,dropApi.itemClass,"GUID","System.UInt64");
    dropApi.count=metadata::Property(api,dropApi.itemClass,"Count","System.UInt32");
    dropApi.config=metadata::Property(api,dropApi.itemClass,"ConFigID","System.UInt32");
    dropApi.equipped=metadata::Property(api,dropApi.itemClass,"IsTakeOn","System.Boolean");
    dropApi.lockOffset=metadata::InstanceOffset(api,dropApi.itemClass,"isLock","System.Boolean",1);
    if(!dropApi.guid||!dropApi.count||!dropApi.config||!dropApi.equipped||!dropApi.lockOffset) {
        Log("[AUTO-DROP] v2 unavailable: Item property/lock layout"); return false;
    }
    dropApi.lootClass=metadata::Class(api,common,"miHoYo.HYG.ExcelData","BEntityCfg");
    dropApi.loot=metadata::Method(api,dropApi.lootClass,OBFS("GetLootConfig"),true,"miHoYo.HYG.ExcelData.BEntityCfg",{"System.UInt32"});
    dropApi.lootType=metadata::Property(api,dropApi.lootClass,"type","System.UInt32");
    dropApi.lootInvalid=metadata::Property(api,dropApi.lootClass,"__invalid","System.Boolean");
    if(!dropApi.loot||!dropApi.lootType||!dropApi.lootInvalid) {
        Log("[AUTO-DROP] v2 unavailable: loot config signature"); return false;
    }
    autoDropReady=true;
    // Nested types can report different namespaces; match the enum field's full type.
    Ptr reasonClass{};
    for(size_t i=0;i<api.classCount(game);++i) {
        Ptr cls=api.classAt(game,i); int value{};
        if(cls&&metadata::Same(api.className(cls),"PlaceFailureReason")&&
            DropEnum(cls,"None","miHoYo.HYG.PacketModule.PlaceFailureReason",value)) {
            if(reasonClass) { reasonClass=nullptr; break; }
            reasonClass=cls;
        }
    }
    dropApi.recoverableReasons.clear();
    for(const char* name:{"None","FailToFindAnyValidPlacementPoints","OverlapWithAvatar","OverlapWithOtherGridEntity"}) {
        int value{};
        if(DropEnum(reasonClass,name,"miHoYo.HYG.PacketModule.PlaceFailureReason",value)) {
            dropApi.recoverableReasons.push_back(value);
            Log("[AUTO-DROP] v4 relocation reason %s=%d",name,value);
        }
    }
    Log("[AUTO-DROP] v4 ready; Temporary=%d Momentary=%d; relocation reasons=%zu",dropApi.temporaryType,dropApi.momentaryType,dropApi.recoverableReasons.size());
    return true;
}
bool SkipAutoDropPickup(uint64_t guid) {
    if(!autoDropEnabled||!autoDropReady) return false;
    // Before the first fresh world sample, defer collection rather than re-pick a drop.
    auto now=GetTickCount64();
    if(!dropHeartbeat||now-dropHeartbeat>1000) return true;
    if(!dropMultiplayer) return false;
    bool dropped{}; Ptr args[]={&guid};
    return !TryInvokeValue(dropApi.dropped,nullptr,args,dropped)||dropped;
}
bool ReadDropItem(Ptr item,int index,DropStack& out) {
    if(!item||api.objectClass(item)!=dropApi.itemClass) return false;
    bool equipped{},locked{};
    memcpy(&locked,static_cast<unsigned char*>(item)+dropApi.lockOffset,1);
    out.index=index;
    if(!TryInvokeValue(dropApi.guid,item,nullptr,out.guid)||!TryInvokeValue(dropApi.count,item,nullptr,out.count)||
        !TryInvokeValue(dropApi.config,item,nullptr,out.config)||!TryInvokeValue(dropApi.equipped,item,nullptr,equipped)) return false;
    out.locked=locked||equipped; return true;
}
bool DropListMethods(Ptr list,Ptr& count,Ptr& item) {
    if(!list) return false;
    Ptr cls=api.objectClass(list);
    if(cls!=dropApi.listClass) {
        count=metadata::Property(api,cls,"Count","System.Int32");
        item=metadata::Property(api,cls,"Item","Proto.Item",{"System.Int32"});
        if(!count||!item) return false;
        dropApi.listCount=count; dropApi.listItem=item; dropApi.listClass=cls;
    }
    count=dropApi.listCount; item=dropApi.listItem; return true;
}
bool ReadDropSource(unsigned source,Ptr& list) {
    if(source==0) return TryInvokeObject(dropApi.bag,nullptr,nullptr,list);
    if(source>2) return false;
    int type=source==1?dropApi.temporaryType:dropApi.momentaryType;
    Ptr args[]={&type};
    return TryInvokeObject(dropApi.typedBag,nullptr,args,list);
}
bool ReadTemporaryDropBag(std::vector<DropStack>& bag) {
    dropSourceCounts={};
    std::unordered_map<uint64_t,size_t> seen;
    for(unsigned source=0;source<dropSourceCounts.size();++source) {
    // GetItemsByBackPackType can reuse a scratch list: consume each source now.
    Ptr list{},countMethod{},itemMethod{};
    if(!ReadDropSource(source,list)) return false;
    if(!list) continue;
    if(!DropListMethods(list,countMethod,itemMethod)) return false;
    int count{};
    if(!TryInvokeValue(countMethod,list,nullptr,count)||count<0||count>4096) return false;
    dropSourceCounts[source]=unsigned(count);
    for(int i=0;i<count;++i) {
        Ptr item{},args[]={&i}; DropStack stack;
        if(!TryInvokeObject(itemMethod,list,args,item)||!ReadDropItem(item,i,stack)) return false;
        stack.source=source;
        if(stack.guid) {
            auto found=seen.find(stack.guid);
            if(found!=seen.end()) {
                const auto& prior=bag[found->second];
                if(prior.config!=stack.config||prior.count!=stack.count||prior.locked!=stack.locked) return false;
                continue; // The temporary queue can also expose the same bag item.
            }
            seen.emplace(stack.guid,bag.size());
        }
        bag.push_back(stack);
    }
    int after{};
    if(!TryInvokeValue(countMethod,list,nullptr,after)||after!=count) return false;
    }
    return true;
}
void StopAutoDrop(const char* reason) {
    autoDropEnabled=false; dropPending={}; dropRelocation={}; dropInterval.Reset();
    WriteAutoDropStatus({reason,0,dropObserved});
    Log("[AUTO-DROP] Stopped: %s",reason);
}
void AutoDropMove(const Snapshot& s) {
    if(dropRelocation.Arrived(s.position,s.heartbeat)) {
        dropNext=s.heartbeat+500;
        WriteAutoDropStatus({"Arrived; resuming drops / đã đổi vị trí, tiếp tục thả đồ",0,dropObserved});
        Log("[AUTO-DROP] v4 relocation confirmed at=(%.2f,%.2f,%.2f)",s.position.x,s.position.y,s.position.z);
        return;
    }
    if(dropRelocation.moving) {
        WriteAutoDropStatus({"Waiting for arrival / chờ đồng bộ vị trí dịch chuyển",0,dropObserved}); return;
    }
    Vec3 target{};
    if(!dropRelocation.Candidate(s.heartbeat,target)) {
        WriteAutoDropStatus({"Waiting to find nearby space / chờ thử đổi vị trí gần đó",0,dropObserved}); return;
    }
    EspEntity player{};
    if(!teleport||!ValidPosition(target)||!TryInvokeValue(playerGet,nullptr,nullptr,player)||
        !CollectEntityValid(player)||EspGuid(player)!=s.playerGuid||EspSerial(player)!=s.playerSerial) return;
    if(!autoDropEnabled||menuVisible) return;
    bool optionA=false,optionB=false,placed=false;
    alignas(16) std::array<unsigned char,120> placement{};
    Ptr args[]={player.data(),&target,&optionA,&optionB,placement.data()};
    bool called=TryInvokeValue(teleport,nullptr,args,placed);
    Log("[AUTO-DROP] v4 relocation candidate=%u called=%d placed=%d target=(%.2f,%.2f,%.2f)",
        dropRelocation.next,called,placed,target.x,target.y,target.z);
    if(!called) { StopAutoDrop("Relocation call failed / gọi đổi vị trí lỗi, đã dừng"); return; }
    if(placed) {
        dropRelocation.Sent(target,s.heartbeat);
        WriteAutoDropStatus({"Moving to nearby space / đang đổi vị trí ngắn",0,dropObserved});
    }
}
void AutoDropTick(const Snapshot& s) {
    if(!autoDropEnabled) { dropPending={}; dropRelocation={}; dropInterval.Reset(); dropPlayer=0; dropScene=0; dropHeartbeat=0; dropNext=0; return; }
    if(AutoCookBusy()) { WriteAutoDropStatus({"Paused for cooking / tạm dừng khi nấu",0,dropObserved}); return; }
    if(s.heartbeat<dropNext) return;
    dropNext=s.heartbeat+500;
    if(!s.playerReady) { dropHeartbeat=0; return; }
    if(!autoDropReady) {
        if(menuVisible||!CollectForeground()) return;
        if(!InitAutoDrop(autoDropImage)) { StopAutoDrop("Interface unavailable; see log / giao diện không khả dụng, xem log"); return; }
    }
    bool multiplayer{};
    if(!TryInvokeValue(dropApi.multi,nullptr,nullptr,multiplayer)) { StopAutoDrop("Cannot read multiplayer state / đọc trạng thái chơi mạng thất bại"); return; }
    dropHeartbeat=s.heartbeat; dropMultiplayer=multiplayer;
    if(!multiplayer) {
        if(dropPlayer) { StopAutoDrop("Left multiplayer / đã thoát chơi mạng"); return; }
        WriteAutoDropStatus({"Waiting for multiplayer / chờ chơi mạng"}); return;
    }
    Ptr manager{};
    if(!collectApi.manager||!TryInvokeObject(collectApi.manager,nullptr,nullptr,manager)||!manager) return;
    auto scene=reinterpret_cast<uintptr_t>(manager);
    if(dropPlayer&&(dropPlayer!=s.playerGuid||dropSerial!=s.playerSerial||dropScene!=scene)) {
        StopAutoDrop("World changed / cảnh hoặc nhân vật đã thay đổi"); return;
    }
    if(!dropPlayer) { dropObserved=0; dropPlayer=s.playerGuid; dropSerial=s.playerSerial; dropScene=scene; }
    if(menuVisible) { WriteAutoDropStatus({"Paused: hide Meguri menu / ẩn menu Meguri để tiếp tục",0,dropObserved}); return; }
    if(!CollectForeground()) { WriteAutoDropStatus({"Paused: game not focused / game không được focus",0,dropObserved}); return; }
    if(!AssistControlsAllowed()) { WriteAutoDropStatus({"Paused: game controls disabled / điều khiển game tạm không khả dụng",0,dropObserved}); return; }
    if(dropRelocation.active) { AutoDropMove(s); return; }
    std::vector<DropStack> bag;
    if(!ReadTemporaryDropBag(bag)) { StopAutoDrop("Backup bag read failed / đọc túi dự phòng thất bại"); return; }
    auto observed=dropPending.Observe(bag,s.heartbeat);
    if(observed==DropObservation::WaitingDelayed) {
        WriteAutoDropStatus({"Still waiting for bag update / túi chưa cập nhật, tiếp tục chờ",unsigned(bag.size()),dropObserved}); return;
    }
    if(observed==DropObservation::Waiting) {
        WriteAutoDropStatus({"Waiting for bag update / chờ cập nhật túi",unsigned(bag.size()),dropObserved}); return;
    }
    if(observed==DropObservation::Changed) { ++dropObserved; dropRelocation={}; }
    auto ordered=SortedDropStacks(bag);
    unsigned locked{},zero{},invalidId{};
    for(const auto& entry:bag) { locked+=entry.locked; zero+=entry.count==0; invalidId+=!entry.guid||!entry.config; }
    auto status=ReadAutoDropStatus();
    status.inventory="Last read / đọc gần nhất: "+std::to_string(bag.size())+" stacks / ngăn; eligible / thả được "+
        std::to_string(ordered.size())+"; locked / khóa "+std::to_string(locked)+"; zero / số lượng 0 "+std::to_string(zero);
    WriteAutoDropStatus(status);
    if(s.heartbeat>=dropInventoryLog) {
        dropInventoryLog=s.heartbeat+10000;
        Log("[AUTO-DROP] v3 inventory queue=%u Temporary=%u Momentary=%u unique=%zu eligible=%zu locked=%u zero=%u invalidId=%u",
            dropSourceCounts[0],dropSourceCounts[1],dropSourceCounts[2],bag.size(),ordered.size(),locked,zero,invalidId);
    }
    if(ordered.empty()) {
        dropRelocation={};
        dropInterval.Reset();
        std::string text=bag.empty()?"Backup bag lists empty / danh sách túi dự phòng trống":
            "Filtered / đã lọc: locked="+std::to_string(locked)+" zero="+std::to_string(zero)+" invalid="+std::to_string(invalidId);
        WriteAutoDropStatus({text,unsigned(bag.size()),dropObserved}); return;
    }
    unsigned interval=ClampAutoDropInterval(autoDropIntervalMs.load());
    if(!dropInterval.Ready(s.heartbeat,interval)) {
        char text[160]{};
        sprintf_s(text,"Next drop in %.1f s / lần thả tiếp theo sau %.1f giây",
            dropInterval.Remaining(s.heartbeat,interval)/1000.f,dropInterval.Remaining(s.heartbeat,interval)/1000.f);
        WriteAutoDropStatus({text,unsigned(ordered.size()),dropObserved}); return;
    }
    const auto target=ordered.front(); int index=target.index;
    Ptr list{},countMethod{},itemMethod{};
    if(!ReadDropSource(target.source,list)||!DropListMethods(list,countMethod,itemMethod)) { StopAutoDrop("Backup list changed / cấu trúc túi dự phòng đã thay đổi"); return; }
    Ptr item{},args[]={&index}; DropStack current;
    if(!TryInvokeObject(itemMethod,list,args,item)||!ReadDropItem(item,target.index,current)||current.locked||
        current.guid!=target.guid||current.config!=target.config||current.count!=target.count) return;
    // The native DropItem stores argument 2 in SceneEntityType and argument 3 in Count.
    // Resolve the item's loot representation through game config; never guess a type ID.
    uint32_t config=target.config,entityType{}; Ptr cfg{},cfgArgs[]={&config}; bool invalid=true;
    if(!TryInvokeObject(dropApi.loot,nullptr,cfgArgs,cfg)||!cfg||api.objectClass(cfg)!=dropApi.lootClass||
        !TryInvokeValue(dropApi.lootInvalid,api.unbox(cfg),nullptr,invalid)||invalid||
        !TryInvokeValue(dropApi.lootType,api.unbox(cfg),nullptr,entityType)||!entityType) {
        StopAutoDrop("No loot representation / vật phẩm không có cấu hình thả hợp lệ"); return;
    }
    if(!autoDropEnabled) return;
    uint32_t count=target.count; int reason{}; bool accepted{};
    Ptr dropArgs[]={item,&entityType,&count,&reason};
    dropInterval.Sent(s.heartbeat);
    dropPending.Begin(target,s.heartbeat); // Arm before dispatch; ambiguous failures are never replayed.
    bool called=TryInvokeValue(dropApi.drop,nullptr,dropArgs,accepted);
    Log("[AUTO-DROP] v3 source=%u guid=%llu config=%u count=%u type=%u called=%d accepted=%d reason=%d",target.source,target.guid,config,count,entityType,called,accepted,reason);
    if(!called) { StopAutoDrop("Drop call failed / gọi thả đồ thất bại"); return; }
    if(!accepted) {
        // A false return did not submit a drop; it must not leave a pending request.
        dropPending={};
        if(std::find(dropApi.recoverableReasons.begin(),dropApi.recoverableReasons.end(),reason)!=dropApi.recoverableReasons.end()) {
            dropRelocation.Begin(s.position,s.heartbeat);
            WriteAutoDropStatus({"Drop rejected; looking for nearby space / thả bị từ chối, chuẩn bị đổi vị trí ngắn",unsigned(ordered.size()),dropObserved});
            return;
        }
        StopAutoDrop("Drop rejected for another reason; see log / bị từ chối thả vì lý do khác, xem log"); return;
    }
    WriteAutoDropStatus({"Drop sent; waiting for update / đã gửi yêu cầu thả, chờ cập nhật túi",unsigned(ordered.size()),dropObserved});
}
unsigned GuardAutoDrop(const Snapshot& s) {
    __try { AutoDropTick(s); return 0; }
    __except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) { return GetExceptionCode(); }
}
void UpdateAutoDrop(const Snapshot& s) {
    try { if(GuardAutoDrop(s)) StopAutoDrop("Native read fault / lỗi đọc, đã tắt"); }
    catch(const std::exception& e) { Log("[AUTO-DROP] %s",e.what()); StopAutoDrop("Operation failed / thao tác lỗi, đã tắt"); }
}
