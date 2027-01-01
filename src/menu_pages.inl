using ui::T;
using namespace ui::palette;
ui::MenuPreferences preferences;
std::filesystem::path preferencesPath;
bool preferencesLoaded{}, preferencesDirty{}, restoreFpsPreference{}, saveFailed{};
ULONGLONG nextSaveAttempt{};
bool automationHotkeyError{},menuHotkeyError{},autoDropHotkeyError{};

void LoadPreferences() {
    preferencesLoaded = true;
    preferencesPath = ui::MenuPreferencesPath();
    if (!ui::ReadMenuPreferences(preferencesPath, preferences)) return;
    ui::language = preferences.english ? ui::Language::English : ui::Language::Vietnamese;
    esp.Configure(preferences.esp);
    preferences.nearby.enabled = preferences.collecting && preferences.collectionMode == 1;
    collection.Configure(preferences.nearby);
    farPickupRadius = preferences.areaRadius;
    farPickupMask = preferences.areaMask;
    autoCollectTools = preferences.switchTools;
    autoEatFood = preferences.eatFood;
    farPickupEnabled = preferences.collecting && preferences.collectionMode == 0;
    fishingDelayMs = preferences.biteDelay;
    fishingInstantMode = preferences.instantCatch;
    autoReelEnabled = preferences.fishing;
    zeroGravityEnabled = preferences.zeroGravity;
    flightEnabled = preferences.flight;
    autoDialogueEnabled = preferences.autoDialogue;
    skipDialogueEnabled = preferences.skipDialogue;
    unlimitedBuildZoom = preferences.unlimitedBuildZoom;
    cardProbeEnabled = preferences.cardEsp;
    autoCook.Configure(preferences.cook);
    uidDisplay.Request(preferences.uid.enabled, preferences.uid.digits);
    restoreFpsPreference = preferences.unlockFps;
    if (preferences.menuHotkey) menuHotkey = preferences.menuHotkey;
    // The bypass starts disabled every session: a bad hook must never crash startup.
    if(preferences.automationHotkey&&!BindableAutomationKey(preferences.automationHotkey,menuHotkey.load())) {
        preferences.automationHotkey=0; preferencesDirty=true;
    }
    automationHotkey=preferences.automationHotkey;
    if(preferences.autoDropHotkey&&!BindableFeatureKey(preferences.autoDropHotkey,menuHotkey.load(),automationHotkey.load())) {
        preferences.autoDropHotkey=0; preferencesDirty=true;
    }
    autoDropHotkey=preferences.autoDropHotkey;
    autoDropIntervalMs=ClampAutoDropInterval(preferences.autoDropIntervalMs);
}

void SavePreferences() {
    const auto now = GetTickCount64();
    if (!preferencesDirty || now < nextSaveAttempt) return;
    saveFailed = !ui::WriteMenuPreferences(preferencesPath, preferences);
    preferencesDirty = saveFailed;
    nextSaveAttempt = saveFailed ? now + 1500 : 0;
}

template<class Value>
void Remember(Value& preference, const Value& value) {
    if (preference == value) return;
    preference = value;
    preferencesDirty = true;
}
std::string HotkeyName(unsigned vk) {
    if(!vk) return T("Chưa gán","Unbound");
    if(vk>=0x30&&vk<=0x39) return std::string(1,char(vk));
    if(vk>=0x41&&vk<=0x5A) return std::string(1,char(vk));
    if(vk>=VK_F1&&vk<=VK_F24) return "F"+std::to_string(vk-VK_F1+1);
    switch(vk) {
    case VK_INSERT:return "Insert"; case VK_DELETE:return "Delete";
    case VK_HOME:return "Home"; case VK_END:return "End";
    case VK_PRIOR:return "PageUp"; case VK_NEXT:return "PageDown";
    case VK_TAB:return "Tab"; case VK_SPACE:return "Space";
    case VK_OEM_3:return "`"; default:break;
    }
    return "VK "+std::to_string(vk);
}
void SetAutomationEnabled(bool enabled) {
    auto settings=collection.Settings();
    unsigned mode=preferences.collectionMode;
    if(farPickupEnabled) mode=0; else if(settings.enabled) mode=1;
    Remember(preferences.collectionMode,mode);
    Remember(preferences.collecting,enabled);
    settings.enabled=mode==1&&enabled; collection.Configure(settings);
    farPickupEnabled=mode==0&&enabled;
}
void UpdateAutomationHotkeys() {
    if(!menuVisible) { menuHotkeyCapturing=false; automationHotkeyCapturing=false; autoDropHotkeyCapturing=false; }
    if(menuHotkeyCaptured.exchange(false)) {
        unsigned vk=menuHotkeyCapturedValue.load();
        menuHotkeyError=vk&&(vk==automationHotkey.load()||vk==autoDropHotkey.load());
        if(vk&&!menuHotkeyError) { menuHotkey=vk; Remember(preferences.menuHotkey,vk); }
    }
    if(automationHotkeyCaptured.exchange(false)) {
        unsigned vk=automationHotkeyCapturedValue.load();
        automationHotkeyError=!BindableFeatureKey(vk,menuHotkey.load(),autoDropHotkey.load());
        if(!automationHotkeyError) { automationHotkey=vk; Remember(preferences.automationHotkey,vk); }
    }
    if(automationToggleRequests.exchange(0)&1u) {
        bool enabled=!(farPickupEnabled||collection.Settings().enabled);
        SetAutomationEnabled(enabled);
    }
    if(autoDropHotkeyCaptured.exchange(false)) {
        unsigned vk=autoDropHotkeyCapturedValue.load();
        autoDropHotkeyError=!BindableFeatureKey(vk,menuHotkey.load(),automationHotkey.load());
        if(!autoDropHotkeyError) { autoDropHotkey=vk; Remember(preferences.autoDropHotkey,vk); }
    }
    if(autoDropToggleRequests.exchange(0)&1u) {
        autoDropEnabled=!autoDropEnabled.load(); WriteAutoDropStatus({});
    }
}

void UpdateFpsPreference() {
    if (!restoreFpsPreference) return;
    const auto snapshot = state.Read();
    if (snapshot.runtimeReady && snapshot.fpsAvailable && snapshot.heartbeat &&
        GetTickCount64() - snapshot.heartbeat < 2000 && state.Push({Action::UnlockFps})) {
        restoreFpsPreference = false;
    }
}
void Hint(const char* zh,const char* en) {
    if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort|ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::BeginTooltip(); ImGui::PushTextWrapPos(ImGui::GetFontSize()*24);
        ImGui::TextUnformatted(T(zh,en)); ImGui::PopTextWrapPos(); ImGui::EndTooltip();
    }
}
void Note(const char* zh,const char* en) {
    ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::PushTextWrapPos(); ImGui::TextUnformatted(T(zh,en)); ImGui::PopTextWrapPos(); ImGui::PopStyleColor();
}
void Card(const char* id,const char* zh,const char* en) {
    ImGui::BeginChild(id,ImVec2(0,0),ImGuiChildFlags_Borders|ImGuiChildFlags_AutoResizeY|ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::TextColored(Accent,"%s",T(zh,en));
}
void EndCard() { ImGui::EndChild(); }
bool Button(const char* id,const char* zh,const char* en,bool primary=false,ImVec2 size=ImVec2(0,0)) {
    if(primary) {
        ImGui::PushStyleColor(ImGuiCol_Button,Primary);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,PrimaryHover);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,PrimaryActive);
        ImGui::PushStyleColor(ImGuiCol_Text,PrimaryInk);
    }
    bool pressed=ImGui::Button(ui::Label(id,zh,en).c_str(),size);
    if(primary) ImGui::PopStyleColor(4);
    return pressed;
}
bool Check(const char* id,const char* zh,const char* en,bool& value) {
    return ImGui::Checkbox(ui::Label(id,zh,en).c_str(),&value);
}
bool Toggle(const char* id,const char* zh,const char* en,bool& value) {
    ImGui::PushID(id); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(T(zh,en));
    ImGui::SameLine(ImGui::GetWindowContentRegionMax().x-42);
    auto at=ImGui::GetCursorScreenPos();
    bool pressed=ImGui::InvisibleButton("switch",ImVec2(42,24),ImGuiButtonFlags_EnableNav);
    if(pressed) value=!value;
    auto draw=ImGui::GetWindowDrawList();
    const bool hovered=ImGui::IsItemHovered();
    const auto fill=value?(hovered?SwitchOnHover:SwitchOn):(hovered?SwitchOffHover:SwitchOff);
    draw->AddRectFilled(at,ImVec2(at.x+42,at.y+24),ImGui::GetColorU32(fill),12);
    draw->AddCircleFilled(ImVec2(at.x+(value?30.f:12.f),at.y+12),8,ImGui::GetColorU32(SwitchKnob),24);
    ImGui::PopID(); return pressed;
}
void DrawGeneral(const Snapshot& s,bool alive) {
    if constexpr(ui::TtxmEdition) {
        ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::PushTextWrapPos();
        ImGui::SetWindowFontScale(1.18f);
        ImGui::TextUnformatted(T(
            "Phiên bản ttxm tối ưu việc cheat ở tầng client và hạn chế anti cheat, tham khảo thêm nhiều phiên bản khác tại",
            "The ttxm edition optimizes client-side cheating and reduces anti-cheat exposure; see more editions at"));
        ImGui::SetWindowFontScale(1.f);
        ImGui::PopTextWrapPos(); ImGui::PopStyleColor();
        ImGui::Spacing();
        if(Button("ttxm-releases","Xem các phiên bản khác trên GitHub","View other releases on GitHub",true,ImVec2(-1,0)))
            ShellExecuteW(nullptr,L"open",L"https://github.com/MegumiKatou02/PetitPlanet-Iris/releases",nullptr,nullptr,SW_SHOWNORMAL);
        ImGui::Spacing();
    }
    Card("unstuck","Thao tác nhanh","Quick actions");
    static ULONGLONG nextUnstuckClick{};
    static bool unstuckQueueFull=false;
    auto now=GetTickCount64();
    ImGui::BeginDisabled(!s.runtimeReady||!s.unstuckReady||!alive||now<s.unstuckNext||now<nextUnstuckClick);
    if(Button("unstuck-now","Thoát kẹt nhanh","Unstuck",true,ImVec2(-1,0))) {
        Command command; command.action=Action::Unstuck;
        command.playerGuid=s.playerGuid; command.playerSerial=s.playerSerial;
        unstuckQueueFull=!state.Push(command);
        if(!unstuckQueueFull) nextUnstuckClick=now+1000;
    }
    ImGui::EndDisabled();
    Note("Dùng chức năng giải cứu sẵn có của game, tuân theo thời gian hồi.","Uses the game's built-in recovery and cooldown.");
    if(!s.unstuckAvailable) Note("Chức năng giải cứu chưa sẵn sàng.","Recovery is not available yet.");
    else if(!s.unstuckReady) Note("Dùng được sau khi nhân vật tải xong.","Available once your character has loaded.");
    if(unstuckQueueFull) Note("Hàng đợi thao tác đã đầy, thử lại sau.","Action queue is full; try again shortly.");
    switch(s.unstuckResult) {
    case UnstuckResult::Requested: Note("Đã gửi yêu cầu giải cứu, chờ game xử lý.","Recovery requested; waiting for the game."); break;
    case UnstuckResult::Rejected: Note("Game không chấp nhận yêu cầu giải cứu; có thể đang hồi hoặc trạng thái hiện tại không cho phép.","The game declined recovery; it may be on cooldown or unavailable in this state."); break;
    case UnstuckResult::Failed: Note("Gọi giải cứu thất bại, hãy xem log.","Recovery call failed; see the log."); break;
    case UnstuckResult::Cooldown: Note("Đừng bấm liên tục, thử lại sau.","Please wait before trying again."); break;
    case UnstuckResult::Cancelled: Note("Trạng thái nhân vật đã đổi hoặc thao tác đã hết hạn, hãy bấm lại.","Character changed or the action expired; click again."); break;
    default: break;
    }
    EndCard();
    Card("performance","Hiệu năng","Performance");
    bool unlock=s.fpsRequested||restoreFpsPreference;
    ImGui::BeginDisabled(!s.runtimeReady||!s.fpsAvailable||!alive);
    if(Toggle("unlock","Bỏ giới hạn FPS","Unlock frame rate",unlock) &&
        state.Push({unlock?Action::UnlockFps:Action::RestoreFps})) {
        restoreFpsPreference=false;
        Remember(preferences.unlockFps,unlock);
    }
    ImGui::EndDisabled(); Hint("Tắt để khôi phục giới hạn FPS gốc của game.","Turn off to restore the game's original frame limit.");
    bool showFps=preferences.showFpsIndicator;
    if(Toggle("fps-indicator","Hiện chỉ báo FPS","Show FPS indicator",showFps))
        Remember(preferences.showFpsIndicator,showFps);
    bool showIndicator=preferences.showAutomationIndicator;
    if(Toggle("automation-indicator","Hiện trạng thái và phím tắt tự động góc trên trái","Show automation status and hotkey in HUD",showIndicator))
        Remember(preferences.showAutomationIndicator,showIndicator);
    Hint("Chỉ điều khiển hiển thị góc trên trái; phím tắt tự động vẫn hoạt động.","Controls the top-left HUD hint only; the automation hotkey remains active.");
    EndCard();
    if(!ui::TtxmEdition) {
    Card("time","Tốc độ thời gian","Time scale");
    float requested=preferences.scale;
    ImGui::BeginDisabled(!s.runtimeReady||!alive);
    ImGui::SetNextItemWidth(-1);
    if(ImGui::SliderFloat("##time-value",&requested,0,10,"%.2f x",ImGuiSliderFlags_AlwaysClamp)&&ValidScale(requested))
        Remember(preferences.scale,requested);
    float w=(ImGui::GetContentRegionAvail().x-30)/4;
    if(Button("apply-scale","Áp dụng","Apply",true,ImVec2(w,0))) state.Push({Action::SetScale,requested});
    ImGui::SameLine(); if(Button("pause-scale","Tạm dừng","Pause",false,ImVec2(w,0))) state.Push({Action::SetScale,0.f});
    ImGui::SameLine(); if(Button("normal-scale","Tốc độ thường","Normal",false,ImVec2(w,0))) { Remember(preferences.scale,1.f); state.Push({Action::SetScale,1.f}); }
    ImGui::SameLine(); if(Button("restore-scale","Khôi phục","Restore",false,ImVec2(w,0))) state.Push({Action::RestoreScale});
    ImGui::EndDisabled(); EndCard();
    Card("position","Dịch chuyển tọa độ","Teleport");
    ImGui::TextDisabled(T("Vị trí hiện tại   %.2f / %.2f / %.2f","Current position   %.2f / %.2f / %.2f"),s.position.x,s.position.y,s.position.z);
    Vec3 target=preferences.target;
    auto send=[&](Action action) { Command c; c.action=action; c.position=target; c.playerGuid=s.playerGuid; c.playerSerial=s.playerSerial; state.Push(c); };
    ImGui::BeginDisabled(!s.runtimeReady||!s.playerReady||!alive);
    ImGui::SetNextItemWidth(-1); ImGui::InputFloat3("##coordinates",&target.x,"%.3f");
    w=(ImGui::GetContentRegionAvail().x-20)/3;
    if(Button("current-position","Lấy vị trí hiện tại","Use current",false,ImVec2(w,0))) target=s.position;
    if(ValidPosition(target)) {
        Remember(preferences.target.x,target.x);
        Remember(preferences.target.y,target.y);
        Remember(preferences.target.z,target.z);
    }
    ImGui::SameLine(); if(Button("save-position","Lưu vị trí","Save position",false,ImVec2(w,0))) send(Action::SavePosition);
    ImGui::SameLine(); ImGui::BeginDisabled(!s.hasSaved);
    if(Button("return-position","Về vị trí đã lưu","Return",false,ImVec2(w,0))) send(Action::ReturnPosition);
    ImGui::EndDisabled(); ImGui::BeginDisabled(!ValidPosition(target));
    if(Button("teleport","Dịch chuyển tới vị trí mục tiêu","Teleport",true,ImVec2(-1,0))) send(Action::Teleport);
    ImGui::EndDisabled(); ImGui::EndDisabled();
    if(!s.playerReady) Note("Vào thế giới game để dùng dịch chuyển.","Enter the game world to use teleport.");
    EndCard();
    }
    Card("hotkey","Phím tắt menu","Menu hotkey");
    char hotkeyLine[64]{};
    sprintf_s(hotkeyLine,"%s: %s",T("Phím tắt hiện tại","Current hotkey"),HotkeyName(menuHotkey.load()).c_str());
    ImGui::TextDisabled("%s",hotkeyLine);
    if(menuHotkeyCapturing.load()) Note("Nhấn phím cần gán (Esc để hủy).","Press the key to bind (Esc cancels).");
    else if(Button("hotkey-set","Đổi phím tắt","Change hotkey",false,ImVec2(-1,0))) {
        autoDropHotkeyCapturing=false; automationHotkeyCapturing=false; menuHotkeyCapturing=true; menuHotkeyError=false;
    }
    if(menuHotkeyError) Note("Phím này đã được tính năng khác dùng, chọn phím khác.","This key is bound to another feature; choose another key.");
    Hint("Mở/đóng menu này, được lưu vào file cài đặt.","Toggles this menu; saved to the settings file.");
    EndCard();
    if(!ui::TtxmEdition) {
    Card("loadlimit","Bỏ qua giới hạn tải","Ignore load limit");
    bool limitOn=ignoreLoadLimit.load();
    if(Toggle("loadlimit-on","Bật bỏ qua","Enable bypass",limitOn)) { ignoreLoadLimit=limitOn; Remember(preferences.ignoreLoadLimit,limitOn); }
    auto limitStatus=loadLimit.Status();
    if(!limitStatus.error.empty()) Note("Cài hook thất bại, xem log.","Hook installation failed; see the log.");
    else if(!limitStatus.attempted) ImGui::TextDisabled("%s",T("Có hiệu lực khi bật.","Takes effect when enabled."));
    else {
        ImGui::TextDisabled("%s %u   %s %u",T("Kiểm tra đã hook","Hooked checks"),limitStatus.hooks,
            T("Đã cho qua","Forced results"),limitStatus.rewrites);
    }
    Hint("Bỏ qua kiểm tra tải phía client khi trồng / trang trí / đặt bản vẽ; nếu server vẫn kiểm tra thì yêu cầu có thể bị từ chối.",
         "Bypasses the client load checks for planting, decoration and blueprint placement.");
    EndCard();
    }
}
void DrawEspPage() {
    auto settings=esp.Settings(); bool changed=false;
    Card("esp-categories","Mục tiêu hiển thị","Visible targets");
    const char* vi[]={"Người chơi khác","NPC","Vật thu thập","Vật rơi","Vật thể khác","Cây","Nụ hoa chưa tưới"};
    const char* en[]={"Other players","NPCs","Collectables","Dropped items","Other objects","Trees","Unwatered flower buds"};
    if(ImGui::BeginTable("categories",2,ImGuiTableFlags_SizingStretchSame)) {
        for(unsigned i=0;i<EspKindCount;++i) {
            ImGui::TableNextColumn(); ImGui::PushID(int(i));
            bool enabled=EspEnabled(settings.mask,static_cast<EspKind>(i));
            if(Check("category",vi[i],en[i],enabled)) { settings.mask=enabled?settings.mask|EspBit(static_cast<EspKind>(i)):settings.mask&~EspBit(static_cast<EspKind>(i)); changed=true; }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if(Button("hide-esp","Ẩn tất cả","Hide all")) { settings.mask=0; changed=true; }
    EndCard();
    Card("esp-style","Kiểu đánh dấu","Marker style");
    changed|=Check("names","Hiện tên","Show names",settings.names); ImGui::SameLine();
    changed|=Check("distance","Hiện khoảng cách","Show distance",settings.distances);
    ImGui::TextUnformatted(T("Phạm vi hiển thị","Display range")); ImGui::SetNextItemWidth(-1);
    changed|=ImGui::SliderFloat("##esp-range",&settings.maxDistance,25,1000,"%.0f m",ImGuiSliderFlags_AlwaysClamp);
    ImGui::TextUnformatted(T("Độ cao đánh dấu","Marker height")); ImGui::SetNextItemWidth(-1);
    changed|=ImGui::SliderFloat("##esp-height",&settings.anchorHeight,-2,3,"%.2f m",ImGuiSliderFlags_AlwaysClamp);
    Hint("Điều chỉnh vị trí chữ so với mục tiêu. Mặc định: 0.","Adjust the marker offset. Default: 0.");
    EndCard();
    Card("card-probe","ESP thẻ bài","Card ESP");
    bool probe=cardProbeEnabled.load();
    if(Toggle("card-probe-enabled","Hiện bài trên tay đối thủ đã biết","Show known opponent cards",probe)) {
        cardProbeEnabled=probe; ++cardEspEpoch; WriteCardEsp({}); Remember(preferences.cardEsp,probe);
    }
    Note("Bật trước khi chia bài; bên phải hiện các lá đã đồng bộ và số lá chưa biết. Công tắc tự lưu.",
        "Enable before dealing. The right overlay shows received cards and unknown counts. Toggle is saved.");
    Note("Lá chưa nhận vẫn là chưa biết; không đảm bảo đồng bộ đủ bài đầu ván.",
        "Cards not received remain unknown. Initial hands may not be fully synchronized.");
    if(probe) {
        ImGui::Text(T("Số lần đồng bộ: %u; sự kiện có ID thẻ mới của đối thủ: %u","Syncs: %u; events with opponent added-card IDs: %u"),cardProbeSamples.load(),cardProbeOtherEvents.load());
        if(cardProbeState==2) Note("Giao diện thẻ bài không khả dụng, hãy xem log.","Card interface unavailable; see log.");
        else if(cardProbeState==1) Note("ESP thẻ bài đã sẵn sàng.","Card ESP is ready.");
    }
    EndCard();
    if(changed) {
        esp.Configure(settings);
        preferences.esp=esp.Settings();
        preferencesDirty=true;
    }
    if(settings.mask&&!esp.Read().available) Note("ESP tạm thời không khả dụng, hãy xem log.","ESP is unavailable. See the log for details.");
}
const char* CollectionLabel(CollectKind kind) {
    switch(kind) {
    case CollectKind::Flower:return T("Hoa","Flowers");
    case CollectKind::Crop:return T("Cây trồng","Crops");
    case CollectKind::Dew:return T("Sương","Dew");
    case CollectKind::Material:return T("Tài nguyên & vật rơi","Resources & drops");
    case CollectKind::Tree:return T("Chặt cây / đào quặng (rìu cuốc)","Chop trees / mine ore (axe)");
    case CollectKind::Beach:return T("Sinh vật bãi biển","Beach creatures");
    case CollectKind::Insect:return T("Côn trùng","Insects");
    case CollectKind::Water:return T("Tưới nước (nụ hoa)","Water flower buds");
    default:return T("Cá (thử nghiệm)","Fish (experimental)");
    }
}
void DrawCollectionPage() {
    auto settings=collection.Settings();
    int mode=int(preferences.collectionMode);
    if(farPickupEnabled) mode=0; else if(settings.enabled) mode=1;
    Card("collect-main","Tự động","Automation");
    bool enabled=mode==0?farPickupEnabled.load():settings.enabled;
    if(Toggle("collect-enabled","Bật tự động","Enable automation",enabled)) {
        SetAutomationEnabled(enabled); settings=collection.Settings();
    }
    int previous=mode;
    ImGui::SetNextItemWidth(-1);
    const char* choices[]={T("Tự động theo vùng","Area automation"),T("Tương tác gần","Nearby interaction")};
    if(ImGui::Combo("##collect-mode",&mode,choices,2)&&mode!=previous) {
        Remember(preferences.collectionMode,unsigned(mode));
        settings.enabled=mode==1&&enabled; collection.Configure(settings); farPickupEnabled=mode==0&&enabled;
    }
    float radius=mode==0?farPickupRadius.load():settings.radius;
    ImGui::TextUnformatted(T("Phạm vi tác dụng","Action range")); ImGui::SetNextItemWidth(-1);
    if(ImGui::SliderFloat("##collection-range",&radius,1,mode==0?AreaAutomationMaxRadius:NearbyAutomationMaxRadius,"%.1f m",ImGuiSliderFlags_AlwaysClamp)) {
        if(mode==0) { farPickupRadius=radius; Remember(preferences.areaRadius,radius); }
        else { settings.radius=radius; collection.Configure(settings); Remember(preferences.nearby.radius,radius); }
    }
    int interval=int(settings.intervalMs); ImGui::TextUnformatted(T("Khoảng cách thao tác","Action interval")); ImGui::SetNextItemWidth(-1);
    if(ImGui::SliderInt("##collection-interval",&interval,0,3000,"%d ms",ImGuiSliderFlags_AlwaysClamp)) {
        settings.intervalMs=unsigned(interval); collection.Configure(settings); Remember(preferences.nearby.intervalMs,settings.intervalMs);
    }
    Hint("Đặt 0 để dùng tốc độ thu thập nhanh nhất.","Set to 0 for the fastest collection rate.");
    EndCard();
    Card("automation-hotkey","Phím tắt tự động","Automation hotkey");
    ImGui::TextDisabled("%s: %s",T("Phím tắt hiện tại","Current hotkey"),HotkeyName(automationHotkey.load()).c_str());
    if(automationHotkeyCapturing) Note("Nhấn phím cần gán, Esc để hủy.","Press a key to bind; Esc cancels.");
    else if(Button("automation-key-set","Gán phím tắt","Bind hotkey",false,ImVec2(-1,0))) {
        autoDropHotkeyCapturing=false; menuHotkeyCapturing=false; automationHotkeyCapturing=true; automationHotkeyError=false;
    }
    if(Button("automation-key-clear","Xóa gán","Clear binding",false,ImVec2(-1,0))) {
        automationHotkeyCapturing=false; automationHotkey=0; Remember(preferences.automationHotkey,0u); automationHotkeyError=false;
    }
    if(automationHotkeyError) Note("Phím không hợp lệ hoặc trùng phím tắt khác, hãy gán lại.","Invalid key or hotkey conflict; choose another key.");
    Note("Bật/tắt công tắc chính của trang, giữ nguyên chế độ và mục đang chọn. Nên dùng F6 hoặc phím chức năng, tránh phím hay dùng khi chat.",
        "Toggles this page, keeping its mode and actions. Prefer F6 or another function key over typing keys.");
    EndCard();
    Card("collect-targets","Mục tự động","Actions");
    auto drawTarget=[&](CollectKind kind) {
        ImGui::PushID(int(kind));
        const unsigned bit=1u<<unsigned(kind);
        unsigned mask=mode==0?farPickupMask.load():settings.mask;
        bool on=(mask&bit)!=0;
        if(ImGui::Checkbox((std::string(CollectionLabel(kind))+"###target").c_str(),&on)) {
            mask=on?mask|bit:mask&~bit;
            if(mode==0) { farPickupMask=mask; Remember(preferences.areaMask,mask); }
            else {
                settings.mask=mask; collection.Configure(settings);
                Remember(preferences.nearby.mask,settings.mask);
            }
        }
        if(mode==0) {
            if(kind==CollectKind::Fish) Hint("Cần cầm cần câu rảnh tay, và tắt trợ lý câu cá.","Requires an idle fishing rod and fishing assist turned off.");
            if(kind==CollectKind::Tree) Hint("Cần cầm rìu/cuốc, hoặc bật tự đổi công cụ.","Hold an axe or enable automatic tool switching.");
            if(kind==CollectKind::Flower) Hint("Dịch chuyển tới gần và xác nhận vị trí rồi mới hái hoa.","Moves close and confirms arrival before picking flowers.");
            if(kind==CollectKind::Water) Hint("Tự lại gần, tưới hàng loạt nụ hoa chưa tưới trong bán kính 2.5 m, mỗi lượt tối đa 16 nụ. Cần cầm bình tưới hoặc bật tự đổi công cụ.",
                "Moves close and waters eligible buds within 2.5 m, up to 16 per batch. Hold a watering can or enable automatic tools.");
        }
        ImGui::PopID();
    };
    auto drawGroup=[&](const char* id,const char* zh,const char* en,std::initializer_list<CollectKind> kinds) {
        ImGui::SeparatorText(T(zh,en));
        bool any=false;
        if(ImGui::BeginTable(id,2,ImGuiTableFlags_SizingStretchSame)) {
            for(auto kind:kinds) {
                if(mode==1&&unsigned(kind)>=CollectNearKindCount) continue;
                ImGui::TableNextColumn(); drawTarget(kind); any=true;
            }
            ImGui::EndTable();
        }
        if(!any) Note("Khả dụng ở chế độ tự động theo vùng.","Available in area automation mode.");
    };
    drawGroup("flora-targets","Thực vật","Flora",{CollectKind::Flower,CollectKind::Crop,CollectKind::Water});
    drawGroup("fauna-targets","Động vật","Fauna",{CollectKind::Fish,CollectKind::Beach,CollectKind::Insect});
    drawGroup("other-targets","Khác","Others",{CollectKind::Material,CollectKind::Dew});
    Note("Vỏ sò, san hô, đống tuyết và đống đất chưa có bộ lọc riêng.",
        "Seashells, coral, snow piles and dirt mounds have no individual filters yet.");
    if(mode==0) {
        ImGui::SeparatorText(T("Hành động dùng chung","Shared tool action"));
        drawTarget(CollectKind::Tree);
        Note("Cây (nhóm thực vật) và quặng (nhóm khác) hiện dùng chung công tắc này.",
            "Trees (Flora) and ore (Others) currently share this toggle.");
    }
    EndCard();
    Card("collect-assist","Trợ lý tự động","Automation helpers");
    bool tools=autoCollectTools,eat=autoEatFood;
    ImGui::BeginDisabled(mode!=0);
    if(Toggle("tools","Tự đổi công cụ cần thiết","Switch tools automatically",tools)) {
        autoCollectTools=tools; Remember(preferences.switchTools,tools);
    }
    ImGui::EndDisabled(); Hint("Dùng công cụ có sẵn trong ba lô, áp dụng cho tự động theo vùng.","Uses tools you own. Available in area automation mode.");
    if(Toggle("food","Tự ăn khi hết thể lực","Eat when stamina is empty",eat)) {
        autoEatFood=eat; Remember(preferences.eatFood,eat);
    }
    Hint("Hãy đặt thức ăn vào thanh thức ăn nhanh trong game trước.","Place food in the game's food quickbar first.");
    bool dropping=autoDropEnabled.load();
    if(Toggle("auto-drop","Tự bỏ ba lô dự phòng khi chơi mạng","Auto-drop temporary bag in multiplayer",dropping)) {
        autoDropEnabled=dropping; WriteAutoDropStatus({});
    }
    Hint("Bỏ cả chồng, chồng nhiều trước; bỏ qua vật bị khóa hoặc đang trang bị.",
        "Drop whole stacks, largest first. Skip locked or equipped items.");
    float dropSeconds=float(autoDropIntervalMs.load())/1000.f;
    ImGui::TextUnformatted(T("Khoảng cách tự bỏ","Auto-drop interval")); ImGui::SetNextItemWidth(-1);
    if(ImGui::SliderFloat("##auto-drop-interval",&dropSeconds,.5f,60.f,"%.1f s",ImGuiSliderFlags_AlwaysClamp)) {
        unsigned interval=ClampAutoDropInterval(static_cast<unsigned>(std::round(dropSeconds*10.f))*100u);
        autoDropIntervalMs=interval; Remember(preferences.autoDropIntervalMs,interval);
    }
    Hint("Lần bỏ đầu cũng chờ để vật thu thập tích lũy; thiết lập khoảng cách được lưu.",
        "Also waits before the first drop so collected items can accumulate. Interval is saved.");
    ImGui::TextDisabled("%s: %s",T("Phím tắt tự bỏ","Auto-drop hotkey"),HotkeyName(autoDropHotkey.load()).c_str());
    if(autoDropHotkeyCapturing) Note("Nhấn phím cần gán, Esc để hủy.","Press a key to bind; Esc cancels.");
    else if(Button("auto-drop-key-set","Gán phím tắt tự bỏ","Bind auto-drop hotkey",false,ImVec2(-1,0))) {
        menuHotkeyCapturing=false; automationHotkeyCapturing=false; autoDropHotkeyCapturing=true; autoDropHotkeyError=false;
    }
    if(Button("auto-drop-key-clear","Xóa phím tắt tự bỏ","Clear auto-drop hotkey",false,ImVec2(-1,0))) {
        autoDropHotkeyCapturing=false; autoDropHotkey=0; Remember(preferences.autoDropHotkey,0u); autoDropHotkeyError=false;
    }
    if(autoDropHotkeyError) Note("Phím không hợp lệ hoặc trùng phím tắt menu/tự động, hãy gán lại.",
        "Invalid key or menu/automation hotkey conflict; choose another key.");
    Note("Khi hết chỗ sẽ tự dịch chuyển đoạn ngắn rồi bỏ tiếp.","Moves a short distance when space is blocked, then resumes dropping.");
    Hint("Chạy khi ẩn menu. Khi bật, tự thu thập bỏ qua vật người chơi bỏ xuống; mặc định tắt sau khi khởi động lại.",
        "Runs with menu hidden. Collection skips player-dropped items while enabled. Off on restart.");
    auto dropStatus=ReadAutoDropStatus();
    if(!autoDropReady) Note("Khởi tạo sau khi vào game và bật; ẩn menu để bắt đầu.","Initializes after enabling in game. Hide the menu to start.");
    if(!dropStatus.text.empty()) ImGui::TextWrapped("%s",dropStatus.text.c_str());
    if(!dropStatus.inventory.empty()) ImGui::TextWrapped("%s",dropStatus.inventory.c_str());
    auto assist=collectionAssist.Read();
    if(eat&&assist.staminaKnown) ImGui::TextDisabled(T("Thể lực hiện tại  %u","Stamina  %u"),assist.stamina);
    if((tools&&mode==0&&!assist.toolAvailable)||(eat&&!assist.eatAvailable)) Note("Một số trợ lý tạm thời không khả dụng, hãy xem log.","A helper is unavailable. See the log for details.");
    EndCard();
    if(enabled) Note(autoReelEnabled?"Tự động tạm dừng khi trợ lý câu cá đang bật.":"Ẩn menu Iris để bắt đầu.",
        autoReelEnabled?"Automation is paused while fishing assist is on.":"Hide the Iris menu to start automation.");
}
void DrawMiscPage() {
    Card("misc-building-camera","Camera xây dựng","Building Camera");
    bool zoom=unlimitedBuildZoom.load();
    if(Toggle("unlimited-build-zoom","Thu xa vô hạn","Unlimited Zoom Out",zoom)) {
        unlimitedBuildZoom=zoom; Remember(preferences.unlimitedBuildZoom,zoom);
    }
    Note("Vẫn cuộn ra xa khi xây dựng và sửa địa hình; tắt để khôi phục phạm vi gốc.",
        "Keep scrolling out in building and terrain editing. Turning this off restores the normal range.");
    Hint("Khoảng cách quá xa có thể vượt phạm vi render của cảnh.","Very distant views may exceed the scene's rendering range.");
    if(zoom&&buildZoomState==0) Note("Đang chờ camera khởi tạo.","Waiting for camera initialization.");
    if(buildZoomState==2) Note("Giao diện camera xây dựng không khả dụng, hãy xem log.","Building camera bindings unavailable; see the log.");
    EndCard();
    Card("misc-dialogue","Trợ lý hội thoại","Dialogue");
    bool automatic=autoDialogueEnabled.load(),skip=skipDialogueEnabled.load();
    if(Toggle("auto-dialogue","Tự động hội thoại","Auto Dialogue",automatic)) {
        autoDialogueEnabled=automatic; Remember(preferences.autoDialogue,automatic);
    }
    Note("Khi giao diện hội thoại mở, nhấn Space mỗi 0.5 giây, kể cả khi có lựa chọn; tạm dừng khi mở menu hoặc rời game.",
        "Presses Space every 0.5 seconds while dialogue is open, including choices. Pauses in the Iris menu or when the game loses focus.");
    if(Toggle("skip-dialogue","Bỏ qua hội thoại (đẩy nhanh)","Skip Dialogue (fast advance)",skip)) {
        skipDialogueEnabled=skip; Remember(preferences.skipDialogue,skip);
    }
    Note("Chế độ nhanh nhấn Space mỗi 0.25 giây; không sửa dữ liệu hội thoại của game.",
        "Fast mode presses Space every 0.25 seconds without changing dialogue data.");
    Hint("Bật rồi ẩn menu Iris là được, hỗ trợ cả hội thoại đang mở. Đóng giao diện hội thoại thì ngừng nhấn.",
        "Enable and hide Iris; already-open conversations are supported. Repeating stops when the dialogue page closes.");
    if((automatic||skip)&&dialogueState==0) Note("Đang chờ giao diện hội thoại khởi tạo.","Waiting for dialogue initialization.");
    if(dialogueState==2) Note("Giao diện trợ lý hội thoại không khả dụng, hãy xem log.","Dialogue bindings unavailable; see the log.");
    EndCard();
    Card("misc-cook","Tự động nấu ăn","Auto Cook");
    auto cv=autoCook.Read(); auto cs=autoCook.Settings(); bool cooking=autoCookEnabled.load();
    if(ImGui::Button(T("Làm mới công thức đã mở khóa","Refresh learned recipes"))) autoCookRefresh=true;
    Hint("Mở giao diện nấu ăn trong game rồi làm mới công thức. Chọn món và số lượng; nguyên liệu và cách nấu sẽ tự khớp.",
        "Open the game's cooking screen and refresh. Select a recipe and quantity; ingredients and cookware are automatic.");
    ImGui::BeginDisabled(cooking||cv.pending);
    bool cookChanged=false;
    auto choose=[&](const char* id,const char* label,unsigned& value,const std::vector<CookOption>& options,bool counts) {
        ImGui::TextUnformatted(label); ImGui::SetNextItemWidth(-1);
        auto it=std::find_if(options.begin(),options.end(),[&](const auto& o){return o.id==value;});
        std::string selected=it!=options.end()?it->name:value?std::to_string(value):T("Chọn...","Select...");
        if(ImGui::BeginCombo(id,selected.c_str())) {
            for(const auto& option:options) {
                ImGui::PushID(int(option.id)); std::string text=option.name;
                if(counts) text+="  ×"+std::to_string(option.count);
                if(ImGui::Selectable(text.c_str(),value==option.id)) { value=option.id; cookChanged=true; }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
    };
    choose("##cook-recipe",T("Công thức đã mở khóa","Learned recipe"),cs.recipe,cv.recipes,false);
    if(!cv.catalogStatus.empty()) ImGui::TextWrapped("%s",cv.catalogStatus.c_str());
    int target=int(cs.target); ImGui::TextUnformatted(T("Số lượng mục tiêu (phần)","Target quantity (servings)")); ImGui::SetNextItemWidth(-1);
    if(ImGui::InputInt("##cook-target",&target)) { cs.target=unsigned(std::clamp(target,1,9999)); cookChanged=true; }
    if(cookChanged) { autoCook.Configure(cs); preferences.cook=cs; preferencesDirty=true; autoCookRefresh=true; }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!cooking&&(!cv.ready||!cs.recipe||cv.pending));
    if(Toggle("auto-cook","Tự nấu tới số lượng mục tiêu","Cook automatically to target",cooking)) autoCookEnabled=cooking;
    ImGui::EndDisabled();
    ImGui::Text(T("Đã xong  %u / %u","Completed  %u / %u"),cv.completed,cv.target?cv.target:cs.target);
    if(!cv.status.empty()) ImGui::TextWrapped("%s",cv.status.c_str());
    Note("Tự chọn nguyên liệu chưa khóa theo công thức. Ẩn menu Iris để chạy; tiếp tục sau khi xác nhận kết quả và cập nhật kho. Hoạt ảnh nấu và màn kết quả hiển thị bình thường.",
        "Automatically selects unlocked ingredients. Hide Iris to run; continues after result and stock confirmation. Cooking animations and result screens display normally.");
    Hint("Chờ nếu chưa nhận phản hồi, không gửi lại. Dừng khi đủ mục tiêu hoặc hết nguyên liệu.",
        "Waits for delayed replies without resending. Stops at target or when ingredients run out.");
    EndCard();
    Card("misc-movement","Trợ lý di chuyển","Movement assists");
    bool gravity=zeroGravityEnabled.load(),fly=flightEnabled.load();
    if(Toggle("zero-gravity","Không trọng lực","Zero gravity",gravity)) {
        zeroGravityEnabled=gravity; Remember(preferences.zeroGravity,gravity);
    }
    Note("Tạm dừng rơi của nhân vật phía client.","Suspend gravity for your character.");
    if(Toggle("flight","Bay","Flight",fly)) {
        flightEnabled=fly; Remember(preferences.flight,fly);
    }
    Note("Space: Y +1; Ctrl: Y -1. Mỗi lần nhấn dịch một bước.",
        "Space: Y +1; Ctrl: Y -1. One step per key press.");
    Note("Khi bay sẽ tạm dừng rơi; ẩn menu và giữ game ở tiền cảnh để dùng.",
        "Flight suspends gravity. Hide the menu and keep the game focused.");
    if(!miscReady) Note("Trợ lý di chuyển chưa sẵn sàng.","Movement assists are not ready yet.");
    EndCard();
}
void DrawAppearancePage() {
    auto snapshot=state.Read();
    bool alive=snapshot.heartbeat&&GetTickCount64()-snapshot.heartbeat<2000;
    auto outfitStatus=outfits.Status();
    static std::vector<OutfitEntry> outfitCatalog;
    static uint64_t outfitCatalogVersion{};
    outfits.CopyCatalog(outfitCatalogVersion,outfitCatalog);
    static char outfitSearch[64]{};
    static char outfitManual[11]{};
    static uint32_t outfitManualSynced{0xFFFFFFFFu};
    static bool outfitManualLoaded{};
    if(!outfitManualLoaded||outfitManualSynced!=preferences.outfitId) {
        std::string text=preferences.outfitManual;
        if(text.empty()&&ValidOutfitId(preferences.outfitId)) text=std::to_string(preferences.outfitId);
        sprintf_s(outfitManual,sizeof(outfitManual),"%s",text.c_str());
        outfitManualSynced=preferences.outfitId;
        outfitManualLoaded=true;
    }
    bool canApply=snapshot.runtimeReady&&snapshot.playerReady&&alive&&!outfitStatus.faulted&&
        (!outfitStatus.initialized||outfitStatus.available);
    bool canLoad=snapshot.runtimeReady&&snapshot.playerReady&&alive&&!outfitStatus.faulted&&
        (!outfitStatus.initialized||outfitStatus.catalogAvailable);
    bool canLookup=snapshot.runtimeReady&&alive&&!outfitStatus.faulted;
    auto send=[&](Action action,uint32_t id) {
        Command command; command.action=action; command.outfitId=id;
        command.playerGuid=snapshot.playerGuid; command.playerSerial=snapshot.playerSerial;
        state.Push(command);
    };
    Card("outfit-local","Ngoại hình cục bộ","Local outfit");
    bool catalogBusy=outfitStatus.catalogLoading&&!outfitStatus.catalogReady;
    ImGui::BeginDisabled(!canLoad||catalogBusy);
    if(Button("load-outfits",
        outfitStatus.catalogReady?"Đọc lại danh sách":"Đọc danh sách ngoại hình",
        outfitStatus.catalogReady?"Reload outfit list":"Load outfit list",
        !outfitStatus.catalogReady,ImVec2(-1,0))) outfits.RequestCatalog();
    ImGui::EndDisabled();
    if(!outfitStatus.initialized) {
        if(!snapshot.runtimeReady)
            Note("Chờ kết nối runtime của game rồi có thể đọc danh sách ngoại hình thủ công.",
                "Waiting for the game runtime before the outfit list can be loaded.");
        else if(!snapshot.playerReady)
            Note("Vào thế giới game rồi bấm nút trên để đọc danh sách ngoại hình.",
                "Enter the game world before loading the outfit list.");
        else
            Note("Chưa khởi tạo; bấm nút trên để đọc danh sách, hoặc áp dụng ID trực tiếp để khởi tạo.",
                "Not initialized. Click the button above to load the list, or apply an ID directly.");
    } else if(!outfitStatus.catalogAvailable) {
        if(!outfitStatus.catalogError.empty())
            Note("Danh sách ngoại hình không khả dụng, có thể nhập ID thủ công.","Outfit list unavailable; enter an ID manually.");
    } else if(catalogBusy) {
        float progress=outfitStatus.catalogTotal?
            float(outfitStatus.catalogLoaded)/float(outfitStatus.catalogTotal):0.f;
        ImGui::ProgressBar(progress,ImVec2(-1,0));
        ImGui::TextDisabled(T("Đang đọc cấu hình ngoại hình  %u / %u","Loading local outfits  %u / %u"),
            outfitStatus.catalogLoaded,outfitStatus.catalogTotal);
    } else if(outfitStatus.catalogReady) {
        ImGui::TextUnformatted(T("Tìm theo tên hoặc ID","Search name or ID"));
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##outfit-search",T("Nhập tên ngoại hình hoặc ID số","Type an outfit name or numeric ID"),
            outfitSearch,sizeof(outfitSearch));
        std::vector<size_t> matches;
        matches.reserve(outfitCatalog.size());
        static int outfitKind{0};
        static const char* kindVi[]={"Tất cả","Trang phục","Tóc","Mắt"};
        static const char* kindEn[]={"All","Clothes","Hair","Eyes"};
        for(int k=0;k<4;++k) {
            if(k) ImGui::SameLine();
            if(ImGui::RadioButton(T(kindVi[k],kindEn[k]),outfitKind==k)) outfitKind=k;
        }
        for(size_t i=0;i<outfitCatalog.size();++i) {
            if(outfitKind&&outfitCatalog[i].kind!=outfitKind-1) continue;
            if(OutfitMatches(outfitCatalog[i],outfitSearch)) matches.push_back(i);
        }
        size_t shown=std::min<size_t>(matches.size(),300);
        float listHeight=48.f;
        if(!matches.empty())
            listHeight=std::min(220.f,10.f+float(std::min<size_t>(matches.size(),7))*30.f);
        ImGui::BeginChild("outfit-list",ImVec2(0,listHeight),ImGuiChildFlags_Borders);
        if(matches.empty()) ImGui::TextDisabled(T("Không có ngoại hình khớp","No matching outfits"));
        for(size_t i=0;i<shown;++i) {
            const auto& entry=outfitCatalog[matches[i]];
            std::string label=OutfitLabel(entry);
            for(char& c:label) if(c=='#') c='@';
            if(WearingOutfit(outfitStatus.worn,entry.id)||entry.id==outfitStatus.wornHair||entry.id==outfitStatus.wornEyes)
                label+=T("  (đang mặc)","  (worn)");
            label+="###outfit";
            label+=std::to_string(entry.id);
            ImGui::PushID(static_cast<int>(entry.id));
            if(ImGui::Selectable(label.c_str(),preferences.outfitId==entry.id,0,ImVec2(0,20))) {
                Remember(preferences.outfitId,entry.id);
                Remember(preferences.outfitManual,std::to_string(entry.id));
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        if(matches.size()>shown)
            Note("Quá nhiều kết quả, chỉ hiện 300 mục đầu, hãy nhập thêm từ khóa.","Too many results; showing the first 300. Refine the search.");
    } else {
        Note("Chưa đọc danh sách ngoại hình, bấm nút trên để bắt đầu.",
            "The outfit list is not loaded. Click the button above to load it.");
        if(!outfitStatus.catalogError.empty())
            Note("Lần đọc trước chưa xong, có thể bấm đọc lại.","The last read did not finish; click load again to retry.");
    }
    const OutfitEntry* selected=nullptr;
    for(const auto& entry:outfitCatalog) if(entry.id==preferences.outfitId) { selected=&entry; break; }
    ImGui::TextDisabled(T("Đã chọn: %s","Selected: %s"),
        selected?OutfitLabel(*selected).c_str():T("chưa chọn","none"));
    float outfitButtonWidth=(ImGui::GetContentRegionAvail().x-10)/2;
    ImGui::BeginDisabled(!canApply||!ValidOutfitId(preferences.outfitId));
    if(Button("apply-outfit","Mặc ngoại hình đã chọn","Apply selected outfit",true,ImVec2(outfitButtonWidth,0)))
        send(Action::ApplyOutfit,preferences.outfitId);
    ImGui::EndDisabled(); ImGui::SameLine();
    ImGui::BeginDisabled(!canApply||!outfitStatus.originalCaptured);
    if(Button("restore-outfit","Khôi phục ngoại hình gốc","Restore original",false,ImVec2(outfitButtonWidth,0)))
        send(Action::RestoreOutfit,0);
    ImGui::EndDisabled();
    ImGui::Spacing(); ImGui::TextUnformatted(T("Nhập ID ngoại hình thủ công","Outfit ID"));
    float outfitIdButtonWidth=110.f;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x-outfitIdButtonWidth-10);
    if(ImGui::InputText("##outfit-id",outfitManual,sizeof(outfitManual),ImGuiInputTextFlags_CallbackCharFilter,
        [](ImGuiInputTextCallbackData* data) -> int { return data->EventChar<'0'||data->EventChar>'9'; }))
        Remember(preferences.outfitManual,std::string(outfitManual));
    uint32_t parsedOutfit{};
    bool validManual=ParseOutfitId(outfitManual,parsedOutfit);
    ImGui::SameLine();
    ImGui::BeginDisabled(!canApply||!validManual);
    if(Button("apply-outfit-id","Áp dụng ID","Apply ID",false,ImVec2(outfitIdButtonWidth,0))) {
        Remember(preferences.outfitId,parsedOutfit);
        send(Action::ApplyOutfit,parsedOutfit);
    }
    ImGui::EndDisabled();
    Hint("Trang phục dùng PutOnCloth; ID tóc/mắt sẽ tự chuyển sang EquipStyle.","Cloth uses PutOnCloth; hairstyle / eye style ids are applied via EquipStyle.");
    ImGui::Spacing();
    float lookupButtonWidth=110.f;
    ImGui::BeginDisabled(!canLookup||!validManual);
    if(Button("lookup-name","Tra tên","Look up name",false,ImVec2(lookupButtonWidth,0)))
        outfits.RequestNameLookup(parsedOutfit);
    ImGui::EndDisabled();
    ImGui::SameLine();
    if(validManual&&outfitStatus.nameFound&&outfitStatus.lookedUpId==parsedOutfit)
        ImGui::TextDisabled(T("ID %u: %s","ID %u: %s"),outfitStatus.lookedUpId,outfitStatus.lookedUpName.c_str());
    else if(validManual&&outfitStatus.lookedUpId==parsedOutfit)
        ImGui::TextDisabled(T("Không tìm thấy tên cho ID %u","No name for ID %u"),outfitStatus.lookedUpId);
    if(outfitManual[0]&&!validManual)
        Note("Nhập ID ngoại hình từ 1 đến 4294967295.","Enter an outfit ID from 1 to 4294967295.");
    if(!outfitStatus.initialized) {
        if(!snapshot.runtimeReady)
            Note("Chờ kết nối runtime của game rồi có thể đọc danh sách ngoại hình thủ công.",
                "Waiting for the game runtime before the outfit list can be loaded.");
    } else if(outfitStatus.faulted)
        Note("Tính năng ngoại hình đã dừng: lỗi truy cập native.","Outfit feature stopped after a native access fault.");
    else if(!outfitStatus.available)
        Note("Ngoại hình cục bộ không khả dụng, hãy xem mục [OUTFIT] trong GMTool.log.","Local outfit is unavailable. See [OUTFIT] in GMTool.log.");
    else {
        if(outfitStatus.applied)
            Note("Đã áp dụng lên nhân vật cục bộ; không lưu vào tài khoản.","Applied to the local player; not saved to the account.");
        else if(!outfitStatus.message.empty())
            ImGui::TextDisabled("%s",outfitStatus.message.c_str());
        if(!outfitStatus.worn.empty()) {
            ImGui::TextDisabled(T("Game báo hiện đang mặc %zu món.","Game reports %zu worn items"),outfitStatus.worn.size());
            std::string ids;
            for(size_t i=0;i<outfitStatus.worn.size();++i) {
                if(i) ids+=", ";
                ids+=std::to_string(outfitStatus.worn[i]);
            }
            ImGui::TextDisabled(T("ID đang mặc: %s","Worn IDs: %s"),ids.c_str());
        }
        if(outfitStatus.wornHair||outfitStatus.wornEyes) {
            char styles[96]{};
            sprintf_s(styles,"%s %u   %s %u",T("Kiểu tóc","Hair"),outfitStatus.wornHair,T("Kiểu mắt","Eyes"),outfitStatus.wornEyes);
            ImGui::TextDisabled("%s",styles);
        }
        if(outfitStatus.originalCaptured)
            ImGui::TextDisabled(T("Đã ghi ngoại hình gốc, có thể khôi phục bất cứ lúc nào.","Original outfit recorded; restore is available."));
        if(!canApply&&snapshot.runtimeReady)
            Note("Vào thế giới game để dùng ngoại hình cục bộ.","Enter the game world to change the local outfit.");
    }
    Note("Chỉ hiển thị trên máy; đổi cảnh, đồng bộ ngoại hình từ server hoặc đăng nhập lại có thể khôi phục; cứ áp dụng lại hoặc bấm khôi phục; đừng lưu ngoại hình trong game.",
        "Local only. Scene changes, server appearance sync or relog may reset it; apply again or restore. Do not save the appearance in-game.");
    EndCard();
    Card("outfit-sets","Bộ ngoại hình","Outfit sets");
    auto buildSet=[&]() {
        std::string csv;
        for(size_t i=0;i<outfitStatus.worn.size();++i) { if(i) csv+=','; csv+=std::to_string(outfitStatus.worn[i]); }
        csv+='|'; csv+=std::to_string(outfitStatus.wornHair);
        csv+='|'; csv+=std::to_string(outfitStatus.wornEyes);
        return csv;
    };
    // Hair / eyes are tracked from what this tool applied; no manual id entry needed.
    for(size_t slot=0;slot<preferences.outfitPresets.size();++slot) {
        auto& saved=preferences.outfitPresets[slot];
        ImGui::PushID(int(slot));
        if(saved.empty()) {
            ImGui::BeginDisabled(outfitStatus.worn.empty());
            char label[40]{};
            sprintf_s(label,"%s %zu",T("Lưu hiện tại vào bộ","Save current to set"),slot+1);
            if(Button("set-save",label,label,false,ImVec2(-1,0))) { saved=buildSet(); SavePreferences(); }
            ImGui::EndDisabled();
        } else {
            ImGui::TextDisabled("%s %zu",T("Bộ","Set"),slot+1);
            // Fixed widths: a full-width button followed by SameLine pushed the
            // later buttons off the card, so the apply/clear buttons were invisible and unclickable.
            float slotWidth=(ImGui::GetContentRegionAvail().x-ImGui::GetStyle().ItemSpacing.x*2)/3.f;
            if(Button("set-apply","Mặc","Apply",true,ImVec2(slotWidth,0))) outfits.RequestSetApply(saved);
            ImGui::SameLine();
            if(Button("set-overwrite","Ghi đè","Overwrite",false,ImVec2(slotWidth,0))) { saved=buildSet(); SavePreferences(); }
            ImGui::SameLine();
            if(Button("set-clear","Xóa","Clear",false,ImVec2(slotWidth,0))) { saved.clear(); SavePreferences(); }
        }
        ImGui::PopID();
    }
    Hint("Mặc sẽ mặc cả bộ trang phục + tóc + mắt của bộ đó.","Apply puts on the set's clothes, hairstyle and eyes."); EndCard();
    Card("luca-fruit","Trái Luca","Luca fruit");
    auto lucaStatus=luca.Status();
    static std::vector<LucaEntry> lucaCatalog;
    static uint64_t lucaCatalogVersion{};
    luca.CopyCatalog(lucaCatalogVersion,lucaCatalog);
    static char lucaSearch[64]{};
    static char lucaManual[11]{};
    static uint32_t lucaManualSynced{0xFFFFFFFFu};
    static bool lucaManualLoaded{};
    if(!lucaManualLoaded||lucaManualSynced!=preferences.lucaId) {
        std::string text=preferences.lucaManual;
        if(text.empty()&&ValidLucaId(preferences.lucaId)) text=std::to_string(preferences.lucaId);
        sprintf_s(lucaManual,sizeof(lucaManual),"%s",text.c_str());
        lucaManualSynced=preferences.lucaId;
        lucaManualLoaded=true;
    }
    bool lucaCanQuery=snapshot.runtimeReady&&alive;
    bool lucaCanApply=snapshot.runtimeReady&&snapshot.playerReady&&alive&&
        !lucaStatus.applyFaulted&&
        (!lucaStatus.initialized||lucaStatus.applyAvailable);
    auto sendLuca=[&](Action action,const std::vector<uint32_t>& ids) {
        Command command; command.action=action; command.lucaIds=ids;
        command.lucaId=ids.empty()?0:ids.front();
        command.playerGuid=snapshot.playerGuid; command.playerSerial=snapshot.playerSerial;
        state.Push(command);
    };
    auto lucaIsSelected=[&](uint32_t id) {
        return std::find(preferences.lucaIds.begin(),preferences.lucaIds.end(),id)!=preferences.lucaIds.end();
    };
    auto toggleLucaSelected=[&](uint32_t id) {
        std::vector<uint32_t> next=preferences.lucaIds;
        auto it=std::find(next.begin(),next.end(),id);
        if(it!=next.end()) next.erase(it);
        else if(next.size()<16) next.push_back(id);
        Remember(preferences.lucaIds,next);
        Remember(preferences.lucaId,next.empty()?0:next.front());
    };
    bool lucaBusy=lucaStatus.catalogLoading&&!lucaStatus.catalogReady;
    ImGui::BeginDisabled(!lucaCanQuery||lucaBusy);
    if(Button("load-luca",
        lucaStatus.catalogReady?"Đọc lại danh sách Luca":"Đọc danh sách Luca",
        lucaStatus.catalogReady?"Reload Luca list":"Load Luca list",
        !lucaStatus.catalogReady,ImVec2(-1,0))) luca.RequestCatalog();
    ImGui::EndDisabled();
    if(!snapshot.runtimeReady)
        Note("Chờ kết nối runtime của game rồi có thể đọc bảng cấu hình Luca.",
            "Waiting for the game runtime before the Luca config table can be read.");
    else if(!lucaStatus.initialized)
        Note("Chưa khởi tạo; bấm nút trên để đọc bảng cấu hình Luca.",
            "Not initialized. Click the button above to read the Luca config table.");
    else if(!lucaStatus.catalogAvailable)
        Note("Danh sách Luca không khả dụng, có thể nhập ID để tra tên.","Luca list unavailable; enter an ID to look up its name.");
    else if(lucaBusy) {
        float progress=lucaStatus.catalogTotal?
            float(lucaStatus.catalogLoaded)/float(lucaStatus.catalogTotal):0.f;
        ImGui::ProgressBar(progress,ImVec2(-1,0));
        ImGui::TextDisabled(T("Đang đọc cấu hình Luca  %u / %u","Loading Luca config  %u / %u"),
            lucaStatus.catalogLoaded,lucaStatus.catalogTotal);
    } else if(lucaStatus.catalogReady) {
        ImGui::TextUnformatted(T("Tìm theo tên hoặc ID","Search name or ID"));
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##luca-search",T("Nhập tên Luca hoặc ID số","Type a Luca name or numeric ID"),
            lucaSearch,sizeof(lucaSearch));
        std::vector<size_t> matches;
        matches.reserve(lucaCatalog.size());
        for(size_t i=0;i<lucaCatalog.size();++i)
            if(LucaMatches(lucaCatalog[i],lucaSearch)) matches.push_back(i);
        size_t shown=std::min<size_t>(matches.size(),300);
        float listHeight=48.f;
        if(!matches.empty())
            listHeight=std::min(220.f,10.f+float(std::min<size_t>(matches.size(),7))*30.f);
        ImGui::BeginChild("luca-list",ImVec2(0,listHeight),ImGuiChildFlags_Borders);
        if(matches.empty()) ImGui::TextDisabled(T("Không có Luca khớp","No matching Luca entries"));
        for(size_t i=0;i<shown;++i) {
            const auto& entry=lucaCatalog[matches[i]];
            std::string label=LucaLabel(entry);
            for(char& c:label) if(c=='#') c='@';
            label+="###luca";
            label+=std::to_string(entry.id);
            ImGui::PushID(static_cast<int>(entry.id));
            if(ImGui::Selectable(label.c_str(),lucaIsSelected(entry.id),0,ImVec2(0,20))) {
                toggleLucaSelected(entry.id);
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        if(matches.size()>shown)
            Note("Quá nhiều kết quả, chỉ hiện 300 mục đầu, hãy nhập thêm từ khóa.","Too many results; showing the first 300. Refine the search.");
    } else {
        Note("Chưa đọc danh sách Luca, bấm nút trên để bắt đầu.",
            "The Luca list is not loaded. Click the button above to load it.");
        if(!lucaStatus.catalogError.empty()) ImGui::TextDisabled("%s",lucaStatus.catalogError.c_str());
    }
    auto lucaNameFor=[&](uint32_t id) -> const LucaEntry* {
        for(const auto& entry:lucaCatalog) if(entry.id==id) return &entry;
        return nullptr;
    };
    ImGui::TextDisabled("%s%zu",T("Đã chọn: ","Selected: "),preferences.lucaIds.size());
    if(!preferences.lucaIds.empty()) {
        std::string chosenText;
        for(size_t i=0;i<preferences.lucaIds.size();++i) {
            if(i) chosenText+=", ";
            uint32_t id=preferences.lucaIds[i];
            const LucaEntry* entry=lucaNameFor(id);
            chosenText+=entry?LucaLabel(*entry):("ID "+std::to_string(id));
        }
        ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::PushTextWrapPos();
        ImGui::TextUnformatted(chosenText.c_str());
        ImGui::PopTextWrapPos(); ImGui::PopStyleColor();
    }
    ImGui::Spacing(); ImGui::TextUnformatted(T("Nhập ID Luca thủ công","Luca ID"));
    float lucaIdButtonWidth=80.f;
    float lucaIdButtonsWidth=lucaIdButtonWidth*2+ImGui::GetStyle().ItemSpacing.x*2;
    ImGui::SetNextItemWidth(std::max(40.f,ImGui::GetContentRegionAvail().x-lucaIdButtonsWidth-10));
    if(ImGui::InputText("##luca-id",lucaManual,sizeof(lucaManual),ImGuiInputTextFlags_CallbackCharFilter,
        [](ImGuiInputTextCallbackData* data) -> int { return data->EventChar<'0'||data->EventChar>'9'; }))
        Remember(preferences.lucaManual,std::string(lucaManual));
    uint32_t parsedLuca{};
    bool validLuca=ParseLucaId(lucaManual,parsedLuca);
    ImGui::SameLine();
    ImGui::BeginDisabled(!lucaCanQuery||!validLuca);
    if(Button("lookup-luca","Tra tên","Look up name",false,ImVec2(lucaIdButtonWidth,0))) {
        Remember(preferences.lucaId,parsedLuca);
        luca.RequestNameLookup(parsedLuca);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!validLuca||preferences.lucaIds.size()>=16);
    if(Button("add-luca","Thêm","Add",false,ImVec2(lucaIdButtonWidth,0))) {
        if(!lucaIsSelected(parsedLuca)) toggleLucaSelected(parsedLuca);
    }
    ImGui::EndDisabled();
    if(validLuca&&lucaStatus.nameFound&&lucaStatus.lookedUpId==parsedLuca)
        ImGui::TextDisabled(T("ID %u: %s","ID %u: %s"),lucaStatus.lookedUpId,lucaStatus.lookedUpName.c_str());
    else if(validLuca&&lucaStatus.lookedUpId==parsedLuca)
        ImGui::TextDisabled(T("Không tìm thấy tên cho ID %u","No name for ID %u"),lucaStatus.lookedUpId);
    if(lucaManual[0]&&!validLuca)
        Note("Nhập ID Luca từ 1 đến 4294967295.","Enter a Luca ID from 1 to 4294967295.");
    float lucaButtonWidth=(ImGui::GetContentRegionAvail().x-10)/2;
    bool lucaHasChoice=!preferences.lucaIds.empty()||validLuca;
    bool lucaSlotBlocked=false;
    if(lucaStatus.unlockedSlots>0&&!lucaStatus.slots.empty()) {
        std::vector<uint32_t> candidate=preferences.lucaIds;
        if(candidate.empty()&&validLuca) candidate.push_back(parsedLuca);
        size_t freeUnlocked=0, neededNew=0;
        lucaSlotBlocked=!LucaSelectionFitsSlots(lucaStatus.slots,lucaStatus.unlockedSlots,
            candidate,freeUnlocked,neededNew);
        if(lucaSlotBlocked) {
            char warning[320]{};
            sprintf_s(warning,T(
                "Chọn vượt quá số ô Luca đã mở khoá: cần thêm %zu ô nhưng chỉ còn %zu ô trống trong %d ô đã mở (tính cả quả đang trang bị) — hãy bớt quả hoặc mở thêm ô.",
                "Selection exceeds unlocked Luca slots: %zu more slot(s) needed but only %zu free of %d unlocked slot(s) (equipped fruits included) — remove some or unlock more."),
                neededNew,freeUnlocked,lucaStatus.unlockedSlots);
            ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(1.f,0.72f,0.30f,1.f));
            ImGui::PushTextWrapPos();
            ImGui::TextUnformatted(warning);
            ImGui::PopTextWrapPos(); ImGui::PopStyleColor();
        }
    }
    ImGui::BeginDisabled(!lucaCanApply||!lucaHasChoice||lucaSlotBlocked);
    if(Button("apply-luca","Áp dụng Luca đã chọn","Apply selected Luca",true,ImVec2(lucaButtonWidth,0))) {
        std::vector<uint32_t> ids=preferences.lucaIds;
        if(ids.empty()&&validLuca) ids.push_back(parsedLuca);
        sendLuca(Action::ApplyLuca,ids);
    }
    ImGui::EndDisabled(); ImGui::SameLine();
    ImGui::BeginDisabled(!lucaCanApply||!lucaStatus.originalCaptured);
    if(Button("restore-luca","Khôi phục Luca gốc","Restore original",false,ImVec2(lucaButtonWidth,0))) {
        // After restoring, nothing is selected anymore: clear the list,
        // the legacy id and the manual ID box.
        Remember(preferences.lucaIds,std::vector<uint32_t>{});
        Remember(preferences.lucaId,0u);
        Remember(preferences.lucaManual,std::string{});
        lucaManual[0]='\0';
        lucaManualSynced=0xFFFFFFFFu;
        sendLuca(Action::RestoreLuca,{});
    }
    ImGui::EndDisabled();
    if(lucaStatus.applied&&!lucaStatus.appliedIds.empty()) {
        std::string appliedText=T("Đã áp dụng Luca: ","Applied Luca: ");
        for(size_t i=0;i<lucaStatus.appliedIds.size();++i) {
            if(i) appliedText+=", ";
            appliedText+=std::to_string(lucaStatus.appliedIds[i])+" ("+T("ô","slot")+" "+
                std::to_string(i<lucaStatus.appliedSlots.size()?lucaStatus.appliedSlots[i]:-1)+")";
        }
        ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::PushTextWrapPos();
        ImGui::TextUnformatted(appliedText.c_str());
        ImGui::PopTextWrapPos(); ImGui::PopStyleColor();
    } else if(lucaStatus.applied) {
        char line[256]{};
        sprintf_s(line,"%s %u  %s %d",T("Đã áp dụng Luca","Applied Luca"),lucaStatus.appliedId,
            T("ô","slot"),lucaStatus.appliedSlot);
        ImGui::TextDisabled("%s",line);
    }
    if(!lucaStatus.applyMessage.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::PushTextWrapPos();
        ImGui::TextUnformatted(lucaStatus.applyMessage.c_str());
        ImGui::PopTextWrapPos(); ImGui::PopStyleColor();
    }
    if(!lucaStatus.slots.empty()) {
        std::string slotText;
        for(size_t i=0;i<lucaStatus.slots.size();++i) {
            if(i) slotText+=", ";
            slotText+=std::to_string(lucaStatus.slots[i]);
        }
        ImGui::TextDisabled(T("Ô cây hành tinh: %s","Planet tree slots: %s"),slotText.c_str());
    }
    if(lucaStatus.applyFaulted)
        Note("Áp dụng Luca đã dừng: lỗi truy cập native.","Luca apply stopped after a native access fault.");
    else if(!lucaStatus.applyAvailable&&lucaStatus.initialized)
        Note("Áp dụng Luca không khả dụng (cần vào hành tinh có cây hành tinh, và đọc danh sách hoặc chạy dò để khởi tạo).",
            "Luca apply unavailable (enter a planet with a planet tree, and load the list or run the probe to initialize).");
    ImGui::Spacing();
    ImGui::BeginDisabled(!lucaCanQuery||lucaStatus.probeRunning);
    if(Button("probe-luca",
        lucaStatus.probeRunning?"Đang dò API runtime...":"Xuất báo cáo dò API Luca",
        lucaStatus.probeRunning?"Probing runtime API...":"Export Luca API probe report",
        false,ImVec2(-1,0))) luca.RequestProbe();
    ImGui::EndDisabled();
    if(lucaStatus.probeRunning)
        Note("Đang liệt kê lớp/phương thức/bảng cấu hình runtime...","Enumerating runtime classes, methods and config tables...");
    else if(lucaStatus.probeFailed&&!lucaStatus.probeMessage.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::PushTextWrapPos();
        ImGui::TextUnformatted((std::string(T("Dò thất bại: ","Probe failed: "))+lucaStatus.probeMessage).c_str());
        ImGui::PopTextWrapPos(); ImGui::PopStyleColor();
    }
    else if(lucaStatus.probeDone) {
        ImGui::TextDisabled(T("Dò xong: %u lớp, %u thành viên","Probe done: %u classes, %u members"),
            lucaStatus.probeClasses,lucaStatus.probeMembers);
        if(!lucaStatus.probeFile.empty())
            ImGui::TextWrapped("%s",lucaStatus.probeFile.c_str());
    }
    Hint("Tên bảng cấu hình chỉ đọc được sau khi giải mã trên máy; báo cáo dò chỉ ghi file cục bộ, không gửi request mạng.",
        "Config names exist only decrypted at runtime; the probe writes a local text file and sends no network requests.");
    Note("“Áp dụng” chỉ đổi trái Luca của cây hành tinh và hiệu ứng nước sông/biển hành tinh tương ứng trên máy, không gửi request lên server, cũng không lưu vào tài khoản; có thể chọn nhiều quả miễn là đủ ô trên cây. Đổi cảnh/đồng bộ server/đăng nhập lại có thể khôi phục, cứ áp dụng lại hoặc bấm khôi phục.",
        "Apply changes the planet tree's Luca fruit and its planet water/river environment locally only; it sends nothing to the server and is not saved to the account. Multiple fruits can be selected as long as the tree has enough slots. Scene changes, server sync or relog may reset it; apply again or restore.");
    EndCard();
    Card("uid-display","UID hiển thị","UID display");
    char digits[21]{};
    preferences.uidDraft.copy(digits,sizeof(digits)-1);
    auto request=[&](bool enabled) {
        if(!uidDisplay.Request(enabled,digits)) return;
        auto next=uidDisplay.Settings();
        Remember(preferences.uid.enabled,next.enabled);
        Remember(preferences.uid.digits,next.digits);
    };
    auto settings=uidDisplay.Settings(); auto status=uidDisplay.Status(); bool enabled=settings.enabled;
    bool valid=ValidDisplayUid(digits);
    ImGui::BeginDisabled(!status.available||(!enabled&&!valid));
    if(Toggle("uid-enabled","Tùy chỉnh UID góc dưới phải","Customize bottom-right UID",enabled)) request(enabled);
    ImGui::EndDisabled();
    ImGui::TextUnformatted(T("Nội dung hiển thị","Display value")); ImGui::SetNextItemWidth(-1);
    if(ImGui::InputText("##uid-value",digits,sizeof(digits),ImGuiInputTextFlags_CallbackCharFilter,
        [](ImGuiInputTextCallbackData* data) -> int { return data->EventChar<'0'||data->EventChar>'9'; }))
        Remember(preferences.uidDraft,std::string(digits));
    valid=ValidDisplayUid(digits);
    Hint("Hỗ trợ 1~10 chữ số, giữ số 0 ở đầu.","Use 1~10 digits. Leading zeros are preserved.");
    ImGui::Spacing(); ImGui::TextDisabled(T("Xem trước","Preview"));
    ImGui::TextColored(Accent,"UID: %s",digits); ImGui::Spacing();
    float w=(ImGui::GetContentRegionAvail().x-10)/2;
    ImGui::BeginDisabled(!status.available||!valid);
    if(Button("apply-uid","Áp dụng","Apply",true,ImVec2(w,0))) request(true);
    ImGui::EndDisabled(); ImGui::SameLine();
    if(Button("restore-uid","Khôi phục hiển thị gốc","Restore original",false,ImVec2(w,0))) request(false);
    if(!valid) Note("Nhập 1~10 chữ số.","Enter 1~10 digits.");
    else if(settings.enabled) Note(status.applied?"Đã áp dụng lên hiển thị góc dưới phải.":"Chờ giao diện UID làm mới.",status.applied?"Applied to the bottom-right label.":"Waiting for the UID display to refresh.");
    Note("Chỉ sửa hiển thị trên máy.","Changes the local display only."); EndCard();
}
bool NavButton(const char* id,const char* label,bool selected,ImVec2 size) {
    ImGui::PushStyleColor(ImGuiCol_Button,selected?NavigationSelected:ImVec4(0,0,0,0));
    ImGui::PushStyleColor(ImGuiCol_Text,selected?Accent:ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    auto pos=ImGui::GetCursorScreenPos(); bool clicked=ImGui::Button((std::string(label)+"###"+id).c_str(),size);
    if(selected) ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(pos.x+12,pos.y+size.y-4),ImVec2(pos.x+size.x-12,pos.y+size.y-2),ImGui::GetColorU32(Accent),1);
    ImGui::PopStyleColor(2); return clicked;
}

void DrawIrisBrand(ImDrawList& draw, ImVec2 origin) {
    const auto point = [origin](float x, float y) { return ImVec2(origin.x+x, origin.y+y); };
    draw.AddRectFilled(origin, point(36,36), IM_COL32(51,39,79,255), 10);
    draw.AddRect(origin, point(36,36), IM_COL32(92,73,133,255), 10);

    const auto center = point(18,19);
    draw.PathLineTo(center);
    draw.PathBezierCubicCurveTo(point(12,15), point(13,9), point(18,5));
    draw.PathBezierCubicCurveTo(point(23,9), point(24,15), center);
    draw.PathFillConvex(IM_COL32(209,192,255,255));
    draw.PathLineTo(center);
    draw.PathBezierCubicCurveTo(point(11,21), point(6,18), point(5,12));
    draw.PathBezierCubicCurveTo(point(12,11), point(16,14), center);
    draw.PathFillConvex(IM_COL32(168,140,244,255));
    draw.PathLineTo(center);
    draw.PathBezierCubicCurveTo(point(20,14), point(24,11), point(31,12));
    draw.PathBezierCubicCurveTo(point(30,18), point(25,21), center);
    draw.PathFillConvex(IM_COL32(168,140,244,255));
    draw.PathLineTo(center);
    draw.PathBezierCubicCurveTo(point(21,24), point(19,29), point(13,31));
    draw.PathBezierCubicCurveTo(point(11,26), point(13,21), center);
    draw.PathFillConvex(IM_COL32(137,107,220,255));
    draw.PathLineTo(center);
    draw.PathBezierCubicCurveTo(point(23,21), point(25,26), point(23,31));
    draw.PathBezierCubicCurveTo(point(17,29), point(15,24), center);
    draw.PathFillConvex(IM_COL32(154,121,231,255));
    draw.AddCircleFilled(center, 2.f, ImGui::GetColorU32(Attention));
    draw.AddText(ImGui::GetFont(), 28.f, point(49,4), ImGui::GetColorU32(ImGuiCol_Text), ui::BrandName);
}
} // anonymous namespace
void DrawPanel(const char* renderer) {
    if(!preferencesLoaded) LoadPreferences();
    UpdateAutomationHotkeys();
    UpdateFpsPreference();
    (void)renderer; DrawEsp(); DrawCardEsp();
    auto viewport=ImGui::GetMainViewport();
    const bool showAutomation=preferences.showAutomationIndicator&&
        (automationHotkey||farPickupEnabled||collection.Settings().enabled);
    if(preferences.showFpsIndicator||showAutomation) {
        ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x+10,viewport->Pos.y+10),ImGuiCond_Always);
        ImGui::SetNextWindowBgAlpha(.88f); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(10,7));
        constexpr ImGuiWindowFlags hudFlags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings|
            ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoFocusOnAppearing;
        if(ImGui::Begin("FPS##PetitPlanetHUD",nullptr,hudFlags)) {
            if(preferences.showFpsIndicator) {
                ImGui::TextColored(Accent,"%.1f FPS",ImGui::GetIO().Framerate);
                if(fpsUnlockActive) { ImGui::SameLine(); ImGui::TextDisabled("%s",T("Đã mở khóa","Unlocked")); }
            }
            if(showAutomation) {
                bool active=farPickupEnabled||collection.Settings().enabled;
                ImGui::TextColored(active?Connected:ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled),"%s: %s  [%s]",T("Tự động","Automation"),
                    active?T("Bật","On"):T("Tắt","Off"),HotkeyName(automationHotkey.load()).c_str());
            }
        }
        ImGui::End(); ImGui::PopStyleVar();
    }
    if(!menuVisible) { SavePreferences(); return; }
    ImVec2 maxSize(std::max(320.f,viewport->Size.x-32),std::max(300.f,viewport->Size.y-24));
    ImVec2 minSize(std::min(580.f,maxSize.x),std::min(500.f,maxSize.y));
    // Fresh profile (no saved menu_height yet, value 0): fit the window height
    // with a small margin so the panel fills the screen instead of a fixed 650.
    float defaultHeight=std::clamp(viewport->Size.y-80.f,minSize.y,maxSize.y);
    float wantedHeight=preferences.menuHeight>0.f?preferences.menuHeight:defaultHeight;
    ImVec2 restoredSize(std::clamp(preferences.menuWidth,minSize.x,maxSize.x),
        std::clamp(wantedHeight,minSize.y,maxSize.y));
    ImGui::SetNextWindowSizeConstraints(minSize,maxSize);
    ImGui::SetNextWindowSize(restoredSize,ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x+std::max(8.f,std::min(24.f,viewport->Size.x-restoredSize.x-8.f)),
        viewport->Pos.y+std::max(8.f,std::min(58.f,viewport->Size.y-restoredSize.y-8.f))),ImGuiCond_FirstUseEver);
    if(ImGui::Begin(ui::MenuWindowName,nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoScrollbar)) {
        auto size=ImGui::GetWindowSize(),position=ImGui::GetWindowPos();
        ImVec2 fittedPosition(
            std::clamp(position.x,viewport->Pos.x+8,viewport->Pos.x+std::max(8.f,viewport->Size.x-size.x-8)),
            std::clamp(position.y,viewport->Pos.y+8,viewport->Pos.y+std::max(8.f,viewport->Size.y-size.y-8)));
        if(position.x!=fittedPosition.x||position.y!=fittedPosition.y) ImGui::SetWindowPos(fittedPosition);
        // Commit on release instead of writing the settings file on every drag
        // frame. FirstUseEver also restores the size after renderer recreation.
        if(!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            Remember(preferences.menuWidth,size.x);
            Remember(preferences.menuHeight,size.y);
        }
        auto s=state.Read(); bool alive=s.heartbeat&&GetTickCount64()-s.heartbeat<2000;
        auto header=ImGui::GetCursorScreenPos(); float y=ImGui::GetCursorPosY(),right=ImGui::GetWindowContentRegionMax().x;
        auto draw=ImGui::GetWindowDrawList();
        DrawIrisBrand(*draw,header);
        ImGui::SetCursorPos(ImVec2(right-156,y+2));
        if(NavButton("lang-vi","VI",ui::language==ui::Language::Vietnamese,ImVec2(49,30))) {
            ui::language=ui::Language::Vietnamese; Remember(preferences.english,false);
        }
        ImGui::SameLine(0,3);
        if(NavButton("lang-en","EN",ui::language==ui::Language::English,ImVec2(49,30))) {
            ui::language=ui::Language::English; Remember(preferences.english,true);
        }
        ImGui::SameLine(0,8); if(Button("close-menu","×","×",false,ImVec2(37,30))) menuVisible=false;
        ImGui::SetCursorPosY(y+52);
        int visiblePages=0;
        for(int i=0;i<int(ui::Page::Count);++i)
            if(ui::PageVisible(static_cast<ui::Page>(i))) ++visiblePages;
        float navWidth=(ImGui::GetContentRegionAvail().x-8*(visiblePages-1))/std::max(1,visiblePages);
        if(!ui::PageVisible(ui::page)) ui::page=ui::Page::General;
        bool firstPage=true;
        for(int i=0;i<int(ui::Page::Count);++i) {
            auto page=static_cast<ui::Page>(i);
            if(!ui::PageVisible(page)) continue;
            if(!firstPage) ImGui::SameLine(0,8);
            firstPage=false;
            ImGui::PushID(i);
            if(NavButton("page",ui::PageName(page),ui::page==page,ImVec2(navWidth,38))) ui::page=page;
            ImGui::PopID();
        }
        ImGui::Spacing();
        const float footerWidth=ImGui::GetContentRegionAvail().x;
        float footerHeight=30.f;
        if(!s.error.empty()) {
            // Keep the wrapped error text inside the footer instead of scrolling the page.
            float errorHeight=ImGui::CalcTextSize(s.error.c_str(),nullptr,false,footerWidth).y;
            footerHeight+=errorHeight+ImGui::GetStyle().ItemSpacing.y;
        }
        ImGui::PushID(int(ui::page));
        ImGui::BeginChild("page-content",ImVec2(0,-footerHeight),ImGuiChildFlags_None);
        switch(ui::page) {
        case ui::Page::General:DrawGeneral(s,alive);break;
        case ui::Page::Esp:if(ui::PageVisible(ui::page)) DrawEspPage();break;
        case ui::Page::Collection:if(ui::PageVisible(ui::page)) DrawCollectionPage();break;
        case ui::Page::Misc:if(ui::PageVisible(ui::page)) DrawMiscPage();break;
        default:DrawAppearancePage();break;
        }
        ImGui::EndChild(); ImGui::PopID();
        auto p=ImGui::GetCursorScreenPos(); bool connected=s.runtimeReady&&alive;
        draw->AddCircleFilled(ImVec2(p.x+4,p.y+10),3,ImGui::GetColorU32(connected&&!saveFailed?Connected:Attention),12);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX()+15);
        const char* status=connected?T("Đã kết nối","Connected"):T("Chờ game","Waiting for game");
        if(saveFailed) status=T("Lưu thất bại, đang thử lại","Save failed, retrying");
        ImGui::TextDisabled("%s",status);
        if(!s.error.empty()) { ImGui::SameLine(); if(Button("retry-runtime","Kết nối lại","Reconnect")) state.Push({Action::Retry}); }
        const char* footer=T("Insert  Hiện / ẩn","Insert  Show / hide");
        char versionText[64]{};
        sprintf_s(versionText,"%s%s",T("Bản ","Version "),PETITPLANET_VERSION_STR);
        float insertWidth=ImGui::CalcTextSize(footer).x;
        float versionWidth=ImGui::CalcTextSize(versionText).x;
        ImGui::SameLine();
        float statusEnd=ImGui::GetCursorPosX();
        ImGui::SetCursorPosX(right-insertWidth); ImGui::TextDisabled("%s",footer);
        float versionX=right-insertWidth-versionWidth-16;
        if(versionX>=statusEnd) {
            ImGui::SameLine(); ImGui::SetCursorPosX(versionX);
            ImGui::TextDisabled("%s",versionText);
        }
        if(!s.error.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text,Attention);
            ImGui::PushTextWrapPos(right);
            ImGui::TextUnformatted(s.error.c_str());
            ImGui::PopTextWrapPos(); ImGui::PopStyleColor();
        }
    }
    ImGui::End();
    SavePreferences();
}
} // namespace gm
