// Luca fruit config table reader, local planet-tree apply/restore
// and a read-only runtime API probe. Everything here runs on the Unity window
// thread through the same dynamic metadata bindings as the other features;
// only native copies cross to the UI. Nothing sends requests to the server.

const char* (*lucaParamName)(Ptr,uint32_t){};
uint32_t (*lucaFieldFlags)(Ptr){};

void EnsureLucaProbeApis() {
    if(!lucaParamName&&table.ready) {
        lucaParamName=reinterpret_cast<decltype(lucaParamName)>(
            table.find("il2cpp_method_get_param_name"));
        if(!Executable(reinterpret_cast<Ptr>(lucaParamName))) lucaParamName=nullptr;
    }
    if(!lucaFieldFlags&&table.ready) {
        lucaFieldFlags=reinterpret_cast<decltype(lucaFieldFlags)>(
            table.find("il2cpp_field_get_flags"));
        if(!Executable(reinterpret_cast<Ptr>(lucaFieldFlags))) lucaFieldFlags=nullptr;
    }
}

struct LucaBindings {
    bool initialized{}, catalogResolved{}, faulted{};
    Ptr excelManager{}, databaseField{}, ensureLoaded{};
    Ptr excelDatabase{}, tableProperty{};
    size_t databaseTableOffset{};
    Ptr tableClass{}, rowsLength{}, rows{}, rowsByKey{};
    Ptr rowClass{}, rowId{}, rowName{}, rowEffect{};
    bool databaseLayoutResolved{};
    Ptr localizeClass{}, localizeName{};
    Ptr typeClass{}, getTypeFromHandle{}, runtimeHandleClass{}, getTable{};
    size_t runtimeHandleValueOffset{};
    bool typeTableResolved{};
    std::string catalogError;
} lucaApi;

struct LucaCatalogBuild {
    bool requested{}, started{}, done{}, failed{};
    unsigned attempts{};
    uint32_t total{}, scanned{};
    std::vector<LucaEntry> entries;
    std::unordered_set<uint32_t> seen;
    ULONGLONG retryAt{};
} lucaBuild;

bool EnsureLucaApply();
void LucaPublishApply();

bool LucaContainsNoCase(const char* text,const char* needle) {
    if(!text||!needle||!*needle) return false;
    size_t length=strlen(needle);
    for(const char* p=text;*p;++p) {
        size_t i=0;
        for(;i<length&&p[i];++i) {
            char a=p[i],b=needle[i];
            if(a>='A'&&a<='Z') a=static_cast<char>(a-'A'+'a');
            if(b>='A'&&b<='Z') b=static_cast<char>(b-'A'+'a');
            if(a!=b) break;
        }
        if(i==length) return true;
    }
    return false;
}

bool LucaHasToken(const char* text) {
    return LucaContainsNoCase(text,"luca")||LucaContainsNoCase(text,"luka")||
        LucaContainsNoCase(text,"planettree")||LucaContainsNoCase(text,"planet_tree")||
        LucaContainsNoCase(text,"hillock");
}

// Class names are unique in this build; the optional anchor avoids selecting an
// unrelated same-named type.
Ptr LucaClass(Ptr image,const char* name,const char* anchor) {
    dynamic_binding::Unique<Ptr> match;
    for(size_t i=0;i<api.classCount(image);++i) {
        Ptr cls=api.classAt(image,i);
        if(strcmp(api.className(cls),name)) continue;
        bool anchored=!anchor;
        if(anchor) {
            Ptr iterator{};
            while(Ptr method=api.methods(cls,&iterator))
                if(!strcmp(api.methodName(method),anchor)) { anchored=true; break; }
        }
        if(anchored) match.Add(cls);
    }
    if(match.Get()) return match.Get();
    throw std::runtime_error(std::string(match.ambiguous?"Ambiguous Luca class: ":"Luca class missing: ")+name);
}

const char* LucaShortName(const char* full) {
    if(!full) return "";
    const char* dot=strrchr(full,'.');
    return dot?dot+1:full;
}

struct LucaTextLayout {
    bool ready{};
    Ptr stringClass{};
    size_t length{}, chars{};
} lucaText;

bool EnsureLucaText() {
    if(lucaText.ready) return true;
    Ptr mscorlib=FindImage("mscorlib.dll");
    if(!mscorlib) throw std::runtime_error("Luca: mscorlib missing");
    lucaText.stringClass=FindClass(mscorlib,"System","String");
    Ptr fields{};
    while(Ptr field=api.fields(lucaText.stringClass,&fields)) {
        const char* name=api.fieldName(field);
        if(!strcmp(name,"_stringLength")) lucaText.length=api.fieldOffset(field);
        if(!strcmp(name,"_firstChar")) lucaText.chars=api.fieldOffset(field);
    }
    if(lucaText.length!=0x10||lucaText.chars!=0x14)
        throw std::runtime_error("Luca: string layout mismatch");
    lucaText.ready=true;
    return true;
}

std::string LucaString(Ptr value) {
    if(!value||!lucaText.ready||api.objectClass(value)!=lucaText.stringClass) return {};
    int length{};
    memcpy(&length,static_cast<unsigned char*>(value)+lucaText.length,4);
    if(length<=0||length>160) return {};
    wchar_t chars[160]{};
    memcpy(chars,static_cast<unsigned char*>(value)+lucaText.chars,
        static_cast<size_t>(length)*sizeof(wchar_t));
    if(chars[length-1]>=0xD800&&chars[length-1]<=0xDBFF) --length;
    for(int i=0;i<length;++i) if(chars[i]<32||chars[i]==127) chars[i]=L' ';
    return DisplayUtf8(chars,length);
}

bool ReadLucaDatabase(std::array<unsigned char,64>& value) {
    value.fill(0);
    if(!lucaApi.databaseField||!api.fieldStaticGetValue) return false;
    __try {
        api.fieldStaticGetValue(lucaApi.databaseField,value.data());
        return true;
    } __except(OutfitIsFatal(GetExceptionCode())?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

// Gets the flat-buffer table from the live ExcelDatabase bytes. The reason
// output explains which step failed so the probe report is actionable.
bool LucaTableFromDatabaseDiag(Ptr getter,Ptr& tableData,std::string& reason) {
    tableData=nullptr;
    reason.clear();
    if(!getter||!lucaApi.databaseLayoutResolved) { reason="table getter or database layout missing"; return false; }
    std::array<unsigned char,64> database{};
    if(!ReadLucaDatabase(database)) { reason="_database static read failed"; return false; }
    Ptr flat{};
    memcpy(&flat,database.data()+lucaApi.databaseTableOffset,sizeof(flat));
    if(!OutfitReadable(flat)) {
        char text[96]{};
        sprintf_s(text,"database flat pointer %p not readable",flat);
        reason=text;
        return false;
    }
    Ptr boxed{};
    if(!TryInvokeObject(getter,database.data(),nullptr,boxed)||!boxed) {
        reason="table getter returned no table";
        return false;
    }
    tableData=api.unbox(boxed);
    if(!tableData) { reason="table unbox failed"; return false; }
    return true;
}

bool LucaTableFromDatabase(Ptr getter,Ptr& tableData) {
    std::string ignored;
    return LucaTableFromDatabaseDiag(getter,tableData,ignored);
}

void LucaEnsureLoaded() {
    if(!lucaApi.ensureLoaded) return;
    Ptr ignored{};
    TryInvokeObject(lucaApi.ensureLoaded,nullptr,nullptr,ignored);
}

bool AcquireLucaTableViaTypeClass(Ptr tableClass,Ptr& tableData) {
    tableData=nullptr;
    if(!lucaApi.typeTableResolved||!api.classGetType||!tableClass) return false;
    Ptr type=api.classGetType(tableClass);
    if(!type) return false;
    alignas(8) unsigned char handle[16]{};
    memcpy(handle+lucaApi.runtimeHandleValueOffset,&type,sizeof(type));
    Ptr handleArgs[]={handle};
    Ptr typeObject{};
    if(!TryInvokeObject(lucaApi.getTypeFromHandle,nullptr,handleArgs,typeObject)||!typeObject)
        return false;
    Ptr tableArgs[]={typeObject};
    Ptr boxed{};
    if(!TryInvokeObject(lucaApi.getTable,nullptr,tableArgs,boxed)||!boxed)
        return false;
    tableData=api.unbox(boxed);
    return tableData!=nullptr;
}

bool AcquireLucaTableViaType(Ptr& tableData) {
    return AcquireLucaTableViaTypeClass(lucaApi.tableClass,tableData);
}

bool AcquireLucaTable(Ptr& tableData) {
    if(LucaTableFromDatabase(lucaApi.tableProperty,tableData)) return true;
    return AcquireLucaTableViaType(tableData);
}

bool LucaReadRow(Ptr row,uint32_t& id,std::string& name,uint8_t* category=nullptr) {
    id=0;
    name.clear();
    if(category) *category=0;
    if(!row) return false;
    if(!TryInvokeValue(lucaApi.rowId,row,nullptr,id)||!ValidLucaId(id)) return false;
    Ptr text{};
    if(TryInvokeObject(lucaApi.rowName,row,nullptr,text)) name=LucaString(text);
    if(category) {
        Ptr effectText{};
        if(lucaApi.rowEffect&&TryInvokeObject(lucaApi.rowEffect,row,nullptr,effectText)) {
            uint32_t effect=0;
            if(ParseLucaEffect(LucaString(effectText),effect))
                *category=static_cast<uint8_t>(LucaCategoryForEffect(effect));
        }
    }
    if(lucaApi.localizeName) {
        Ptr args[]={&id};
        Ptr localized{};
        if(TryInvokeObject(lucaApi.localizeName,nullptr,args,localized)) {
            std::string value=LucaString(localized);
            if(!value.empty()) name=std::move(value);
        }
    }
    return true;
}

void InitLucaCatalog() {
    if(lucaApi.initialized) return;
    lucaApi.initialized=true;
    luca.MarkInitialized();
    try {
        EnsureOutfitFieldApis();
        EnsureLucaProbeApis();
        Ptr common=FindImage("Assembly-Common.dll");
        if(!common) throw std::runtime_error("Assembly-Common.dll missing");
        EnsureLucaText();
        lucaApi.excelManager=OutfitClass(common,"ExcelDataManager","_database",true);
        lucaApi.databaseField=OutfitStaticField(lucaApi.excelManager,"_database",
            "miHoYo.HYG.ExcelData.ExcelDatabase");
        try {
            lucaApi.ensureLoaded=Method(lucaApi.excelManager,"EnsureFullLoaded","System.Void",{});
            OutfitSignature(lucaApi.ensureLoaded,true,"System.Void",{});
        } catch(const std::exception&) {
            lucaApi.ensureLoaded=nullptr;
        }
        lucaApi.excelDatabase=OutfitClass(common,"ExcelDatabase","GetRootAsExcelDatabase");
        uint32_t align{};
        int databaseSize=api.valueSize(lucaApi.excelDatabase,&align);
        if(databaseSize<static_cast<int>(sizeof(void*)*2)||databaseSize>64)
            throw std::runtime_error("Luca database size mismatch");
        size_t databaseSizeValue=static_cast<size_t>(databaseSize);
        {
            Ptr iterator{};
            bool found=false;
            while(Ptr field=api.fields(lucaApi.excelDatabase,&iterator)) {
                if(strcmp(api.fieldName(field),"__p")) continue;
                if(strcmp(api.typeName(api.fieldType(field)),"Google.FlatBuffers.Table"))
                    throw std::runtime_error("Luca database __p type mismatch");
                size_t offset=api.fieldOffset(field);
                if(offset<2*sizeof(void*)||offset-2*sizeof(void*)>databaseSizeValue)
                    throw std::runtime_error("Luca database __p offset mismatch");
                lucaApi.databaseTableOffset=offset-2*sizeof(void*);
                lucaApi.databaseLayoutResolved=true;
                found=true;
                break;
            }
            if(!found) throw std::runtime_error("Luca database __p field missing");
        }
        // Match the table getter by return type so a differently named accessor
        // still resolves.
        lucaApi.tableProperty=nullptr;
        {
            dynamic_binding::Unique<Ptr> match;
            Ptr iterator{};
            while(Ptr property=api.properties(lucaApi.excelDatabase,&iterator)) {
                Ptr getter=api.getter(property);
                if(!getter||api.paramCount(getter)) continue;
                const char* type=api.typeName(api.returnType(getter));
                if(LucaContainsNoCase(type,"LucaHeartCfgTable")) match.Add(getter);
            }
            lucaApi.tableProperty=match.Get();
        }
        if(!lucaApi.tableProperty) {
            try { lucaApi.tableProperty=Property(lucaApi.excelDatabase,"LucaHeartCfgTable"); }
            catch(const std::exception&) {}
        }
        if(!lucaApi.tableProperty)
            throw std::runtime_error("LucaHeartCfgTable property missing");
        std::string tableName(LucaShortName(api.typeName(api.returnType(lucaApi.tableProperty))));
        lucaApi.tableClass=LucaClass(common,tableName.c_str(),"Rows");
        lucaApi.rowsLength=Property(lucaApi.tableClass,"RowsLength");
        OutfitSignature(lucaApi.rowsLength,false,"System.Int32",{});
        dynamic_binding::Unique<Ptr> rowsMatch;
        Ptr methodIterator{};
        while(Ptr method=api.methods(lucaApi.tableClass,&methodIterator)) {
            if(strcmp(api.methodName(method),"Rows")) continue;
            if(api.paramCount(method)!=1||api.generic(method)) continue;
            if(strcmp(api.typeName(api.param(method,0)),"System.Int32")) continue;
            rowsMatch.Add(method);
        }
        if(!rowsMatch.Get())
            throw std::runtime_error(std::string(rowsMatch.ambiguous?"Ambiguous Luca Rows method":"Luca Rows method missing"));
        lucaApi.rows=rowsMatch.Get();
        std::string rowType(api.typeName(api.returnType(lucaApi.rows)));
        lucaApi.rowClass=LucaClass(common,LucaShortName(rowType.c_str()),"GetMainKey");
        lucaApi.rowId=nullptr;
        lucaApi.rowName=nullptr;
        auto tryRowProperty=[&](const char* propertyName,const char* typeA,const char* typeB,Ptr& out) {
            if(out) return;
            try {
                Ptr property=Property(lucaApi.rowClass,propertyName);
                const char* type=api.typeName(api.returnType(property));
                if(!strcmp(type,typeA)||(typeB&&!strcmp(type,typeB))) out=property;
            } catch(const std::exception&) {}
        };
        tryRowProperty("lucaid","System.UInt32","System.Int32",lucaApi.rowId);
        tryRowProperty("id","System.UInt32","System.Int32",lucaApi.rowId);
        if(!lucaApi.rowId) {
            Ptr iterator{};
            Ptr fallback=nullptr;
            while(Ptr property=api.properties(lucaApi.rowClass,&iterator)) {
                Ptr getter=api.getter(property);
                if(!getter||api.paramCount(getter)) continue;
                const char* type=api.typeName(api.returnType(getter));
                if(!strcmp(type,"System.UInt32")) { lucaApi.rowId=getter; break; }
                if(!fallback&&!strcmp(type,"System.Int32")) fallback=getter;
            }
            if(!lucaApi.rowId) lucaApi.rowId=fallback;
        }
        if(!lucaApi.rowId) throw std::runtime_error("Luca row id property missing");
        tryRowProperty("lucaname","System.String",nullptr,lucaApi.rowName);
        tryRowProperty("name","System.String",nullptr,lucaApi.rowName);
        // Optional: the effect id string ("1", "12", ...) groups the fruit into
        // the game's Luca categories; missing binding leaves the group unknown.
        lucaApi.rowEffect=nullptr;
        tryRowProperty("effect","System.String",nullptr,lucaApi.rowEffect);
        if(!lucaApi.rowName) {
            Ptr iterator{};
            Ptr fallback=nullptr;
            while(Ptr property=api.properties(lucaApi.rowClass,&iterator)) {
                Ptr getter=api.getter(property);
                if(!getter||api.paramCount(getter)) continue;
                if(strcmp(api.typeName(api.returnType(getter)),"System.String")) continue;
                if(LucaContainsNoCase(api.propertyName(property),"name")) { lucaApi.rowName=getter; break; }
                if(!fallback) fallback=getter;
            }
            if(!lucaApi.rowName) lucaApi.rowName=fallback;
        }
        if(!lucaApi.rowName) throw std::runtime_error("Luca row name property missing");
        // Localized name accessor (PlanetTree.GetLucaLocalizedName(UInt32)); used
        // as a probe cross-check and as a name fallback when lucaname is a key.
        lucaApi.localizeClass=nullptr;
        lucaApi.localizeName=nullptr;
        try {
            Ptr game=FindImage("Assembly-CSharp.dll");
            if(game) {
                dynamic_binding::Unique<Ptr> match;
                for(size_t i=0;i<api.classCount(game);++i) {
                    Ptr cls=api.classAt(game,i);
                    if(strcmp(api.className(cls),"PlanetTree")) continue;
                    Ptr iterator{};
                    while(Ptr method=api.methods(cls,&iterator)) {
                        if(strcmp(api.methodName(method),"GetLucaLocalizedName")) continue;
                        uint32_t impl{};
                        if((api.methodFlags(method,&impl)&0x10)==0) continue;
                        if(api.paramCount(method)!=1) continue;
                        if(strcmp(api.typeName(api.param(method,0)),"System.UInt32")) continue;
                        if(strcmp(api.typeName(api.returnType(method)),"System.String")) continue;
                        match.Add(method);
                        break;
                    }
                }
                lucaApi.localizeName=match.Get();
            }
        } catch(const std::exception&) { lucaApi.localizeName=nullptr; }
        lucaApi.rowsByKey=nullptr;
        try {
            lucaApi.rowsByKey=Method(lucaApi.tableClass,"RowsByKey",rowType.c_str(),{"System.UInt32"});
        } catch(const std::exception&) { lucaApi.rowsByKey=nullptr; }
        // GetTable(Type) fallback for the id->name table.
        try {
            Ptr mscorlib=FindImage("mscorlib.dll");
            if(!mscorlib) throw std::runtime_error("mscorlib missing");
            lucaApi.typeClass=FindClass(mscorlib,"System","Type");
            lucaApi.getTypeFromHandle=Method(lucaApi.typeClass,"GetTypeFromHandle",
                "System.Type",{"System.RuntimeTypeHandle"});
            lucaApi.runtimeHandleClass=FindClass(mscorlib,"System","RuntimeTypeHandle");
            Ptr iterator{};
            bool handleFound=false;
            while(Ptr field=api.fields(lucaApi.runtimeHandleClass,&iterator)) {
                if(strcmp(api.fieldName(field),"value")) continue;
                size_t offset=api.fieldOffset(field);
                if(offset<2*sizeof(void*)) throw std::runtime_error("RuntimeTypeHandle value offset");
                lucaApi.runtimeHandleValueOffset=offset-2*sizeof(void*);
                handleFound=true;
                break;
            }
            if(!handleFound) throw std::runtime_error("RuntimeTypeHandle value missing");
            lucaApi.getTable=Method(lucaApi.excelManager,"GetTable",
                "miHoYo.HYG.IExcelDataTable",{"System.Type"});
            lucaApi.typeTableResolved=true;
        } catch(const std::exception&) {
            lucaApi.typeTableResolved=false;
        }
        lucaApi.catalogResolved=true;
        luca.SetCatalog(true,false,false,0,0,{},GetTickCount64());
    } catch(const std::exception& e) {
        lucaApi.catalogResolved=false;
        lucaApi.catalogError=e.what();
        lucaBuild.failed=true;
        luca.SetCatalog(false,false,false,0,0,e.what(),GetTickCount64());
    }
    // The apply bindings are independent of the config table; resolve them
    // together so the panel can report availability before the first click.
    if(EnsureLucaApply()) LucaPublishApply();
}

bool EnsureLuca() {
    if(!lucaApi.initialized) InitLucaCatalog();
    return lucaApi.catalogResolved&&!lucaApi.faulted;
}

void LucaFailCatalog(const std::string& error) {
    lucaBuild.started=false;
    lucaBuild.scanned=0;
    lucaBuild.total=0;
    lucaBuild.entries.clear();
    lucaBuild.seen.clear();
    lucaBuild.attempts=0;
    lucaBuild.retryAt=GetTickCount64()+30000;
    lucaBuild.failed=true;
    lucaApi.catalogError=error;
    luca.SetCatalog(true,false,false,0,0,error,GetTickCount64());
}

void UpdateLucaCatalog(ULONGLONG now) {
    bool requested=luca.TakeCatalogRequest();
    if(!requested&&!lucaBuild.requested) return;
    if(requested) {
        if(!lucaApi.initialized) InitLucaCatalog();
        if(!lucaApi.catalogResolved) {
            luca.SetCatalog(false,false,false,0,0,
                lucaApi.catalogError.empty()?"Luca catalog unavailable":lucaApi.catalogError,now);
            return;
        }
        lucaBuild.requested=true;
        lucaBuild.started=false;
        lucaBuild.done=false;
        lucaBuild.failed=false;
        lucaBuild.scanned=0;
        lucaBuild.total=0;
        lucaBuild.attempts=0;
        lucaBuild.retryAt=0;
        lucaBuild.entries.clear();
        lucaBuild.seen.clear();
        lucaApi.catalogError.clear();
        luca.SetCatalog(true,false,false,0,0,{},now);
    }
    if(!lucaApi.catalogResolved||lucaBuild.failed||lucaBuild.done||now<lucaBuild.retryAt) return;
    if(!lucaBuild.started) {
        LucaEnsureLoaded();
        Ptr table{};
        if(!AcquireLucaTable(table)) {
            lucaBuild.retryAt=now+2000;
            if(++lucaBuild.attempts>=5) LucaFailCatalog("Luca config table is not loaded");
            return;
        }
        int length{};
        if(!TryInvokeValue(lucaApi.rowsLength,table,nullptr,length)||length<=0) {
            lucaBuild.retryAt=now+2000;
            if(++lucaBuild.attempts>=5) LucaFailCatalog("Luca config table is empty");
            return;
        }
        lucaBuild.total=static_cast<uint32_t>(std::min(length,20000));
        lucaBuild.started=true;
        luca.SetCatalog(true,true,false,0,lucaBuild.total,{},now);
    }
    Ptr table{};
    if(!AcquireLucaTable(table)) {
        LucaFailCatalog("Luca config table became unavailable");
        return;
    }
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(1);
    while(lucaBuild.scanned<lucaBuild.total) {
        uint32_t index=lucaBuild.scanned++;
        Ptr args[]={&index};
        Ptr boxed{};
        if(!TryInvokeObject(lucaApi.rows,table,args,boxed)||!boxed) continue;
        Ptr row=api.unbox(boxed);
        uint32_t id{}; std::string name; uint8_t category{};
        if(!LucaReadRow(row,id,name,&category)) continue;
        if(!lucaBuild.seen.insert(id).second) continue;
        lucaBuild.entries.push_back({id,std::move(name),category});
        if((lucaBuild.scanned&15)==0&&std::chrono::steady_clock::now()>=deadline) break;
    }
    luca.SetCatalog(true,true,false,lucaBuild.scanned,lucaBuild.total,{},now);
    if(lucaBuild.scanned<lucaBuild.total) return;
    if(lucaBuild.entries.empty()) {
        LucaFailCatalog("No Luca rows could be read");
        return;
    }
    std::sort(lucaBuild.entries.begin(),lucaBuild.entries.end(),
        [](const LucaEntry& a,const LucaEntry& b) {
            if(a.category!=b.category) return a.category<b.category;
            if(a.name!=b.name) return a.name<b.name;
            return a.id<b.id;
        });
    luca.PublishCatalog(std::move(lucaBuild.entries),now);
    lucaBuild.done=true;
}

unsigned GuardLucaCatalog(ULONGLONG now) {
    __try { UpdateLucaCatalog(now); return 0; }
    __except(OutfitIsFatal(GetExceptionCode())?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) { return GetExceptionCode(); }
}

bool LucaLookupName(uint32_t id,std::string& name) {
    name.clear();
    if(!id||!EnsureLuca()) return false;
    Ptr table{};
    if(!AcquireLucaTable(table)) return false;
    if(lucaApi.rowsByKey) {
        Ptr args[]={&id};
        Ptr boxed{};
        if(TryInvokeObject(lucaApi.rowsByKey,table,args,boxed)&&boxed) {
            uint32_t foundId{}; std::string foundName;
            if(LucaReadRow(api.unbox(boxed),foundId,foundName)&&foundId==id) {
                name=std::move(foundName);
                return true;
            }
        }
    }
    int length{};
    if(!TryInvokeValue(lucaApi.rowsLength,table,nullptr,length)||length<=0) return false;
    uint32_t limit=static_cast<uint32_t>(std::min(length,20000));
    for(uint32_t i=0;i<limit;++i) {
        Ptr args[]={&i};
        Ptr boxed{};
        if(!TryInvokeObject(lucaApi.rows,table,args,boxed)||!boxed) continue;
        uint32_t foundId{}; std::string foundName;
        if(!LucaReadRow(api.unbox(boxed),foundId,foundName)) continue;
        if(foundId!=id) continue;
        name=std::move(foundName);
        return true;
    }
    return false;
}

void UpdateLucaNameLookup() {
    uint32_t id{};
    if(!luca.TakeNameLookup(id)) return;
    std::string name;
    bool found=LucaLookupName(id,name);
    luca.SetNameLookup(id,std::move(name),found);
}

unsigned GuardLucaNameLookup() {
    __try { UpdateLucaNameLookup(); return 0; }
    __except(OutfitIsFatal(GetExceptionCode())?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) { return GetExceptionCode(); }
}

// ---- Local Luca apply/restore (client-side planet-tree edit) ----------------
// PlanetTree.SendLucaActivateReq etc. are server requests and can change saved
// account state. This path only edits the live EICPlanetTree's displayed fruits
// through EICPlanetTree.ApplySlotLucaBall, then confirms by reading the tree's
// LucaDataList / slot layout back. Nothing is sent to the server.

struct LucaApplyBindings {
    bool initialized{}, resolved{}, faulted{};
    Ptr getTree{}, getLucaData{}, getSlotLayout{};
    Ptr applySlot{};
    Ptr lucaDataClass{};
    size_t slotIdxOffset{}, idOffset{}, activateOffset{};
    size_t treeDataListOffset{}, tempGoOffset{}, onBranchOffset{}, tempSwapTargetOffset{}, tempSwapSnapshotOffset{};
    Ptr isSlotUnlocked{}, getUnlockedSlotNum{}, setLucaBall{}, setLucaBallTemporary{};
    // LucaHeartData (global Luca-heart state used by the planet environment).
    Ptr getHeart{};
    Ptr heartClass{}, heartFind{}, heartEquip{}, heartUnEquip{}, heartEquippedIds{}, heartByEffect{};
    Ptr heartFindEx{}, heartById{}, heartExecute{};
    size_t heartDatasOffset{}, heartExecuteOffset{}, heartEffectsDictOffset{}, heartEffectsCountOffset{};
    size_t heartActivatedOffset{};   // LucaHeartData.ActivatedLucaHeartList (+0x20)
    Ptr heartListClear{}, heartListAdd{};   // List<UInt32>.Clear() / Add(UInt32)
    size_t heartDatasCountOffset{}, singleIdOffset{}, singleSlotOffset{}, singleEquippedOffset{};
    size_t singleUnlockedOffset{}, singleIsPtPlayedOffset{}, singleCfgOffset{}, singleEffectCfgsOffset{};
    Ptr singleClass{};
    std::string heartError;
    std::string error;
} lucaApplyApi;

struct LucaHeartSnapshot {
    uint32_t id{};
    uint32_t slot{};
    bool equipped{};
    bool unlocked{};
    bool isPtPlayed{};
};

struct LucaPatchedEntry {
    Ptr object{};
    int32_t originalSlot{};
    uint32_t originalId{};
    bool originalActive{};
};

struct LucaApplyState {
    bool captured{};
    std::vector<uint32_t> originalLayout;
    uint32_t appliedId{};            // first applied id (legacy single-fruit view)
    int32_t appliedSlot{-1};         // slot of the first applied id
    std::vector<uint32_t> appliedIds;
    std::vector<int32_t> appliedSlots;
    bool applied{};
    // Direct LucaDataList entry edits (used when ApplySlotLucaBall does not
    // accept the change). Remember the original entry values for restore.
    std::vector<LucaPatchedEntry> patchedEntries;
    // Heart (environment/water) apply: record what the game had equipped so
    // restore can put the heart state back exactly.
    bool heartApplied{};
    uint32_t heartAppliedId{};
    std::vector<uint32_t> heartAppliedIds;
    std::vector<uint32_t> heartOriginalEquipped;
    std::vector<uint32_t> heartOriginalActivated;
    bool heartOriginalActivatedCaptured{};
    std::vector<LucaHeartSnapshot> heartOriginalSnaps;
    std::string message{"Local Luca apply not used yet"};
} lucaApply;

struct LucaSlotInfo {
    int32_t slot{};
    uint32_t id{};
    bool active{};
    Ptr object{};
};

bool LucaReadUIntList(Ptr list,std::vector<uint32_t>& result,size_t limit) {
    result.clear();
    if(!list) return false;
    Ptr cls=api.objectClass(list);
    const char* name=cls?api.className(cls):nullptr;
    const char* namespaze=cls?api.classNamespace(cls):nullptr;
    if(!name||!namespaze||strcmp(name,"List`1")||strcmp(namespaze,"System.Collections.Generic")) return false;
    auto* object=static_cast<unsigned char*>(list);
    Ptr items{};
    int32_t size{};
    memcpy(&items,object+OutfitListItemsOffset,sizeof(items));
    memcpy(&size,object+OutfitListSizeOffset,sizeof(size));
    if(size<0||static_cast<size_t>(size)>limit) return false;
    if(!size) return true;
    if(!OutfitReadable(items)) return false;
    int64_t capacity{};
    memcpy(&capacity,static_cast<unsigned char*>(items)+OutfitArrayLengthOffset,sizeof(capacity));
    if(capacity<size||capacity>static_cast<int64_t>(limit)) return false;
    auto* data=static_cast<unsigned char*>(items)+OutfitArrayDataOffset;
    if(!OutfitReadable(data)) return false;
    result.reserve(static_cast<size_t>(size));
    for(int32_t i=0;i<size;++i) {
        uint32_t value{};
        memcpy(&value,data+static_cast<size_t>(i)*sizeof(value),sizeof(value));
        result.push_back(value);
    }
    return true;
}

bool LucaReadObjectList(Ptr list,std::vector<Ptr>& result,size_t limit) {
    result.clear();
    if(!list) return false;
    Ptr cls=api.objectClass(list);
    const char* name=cls?api.className(cls):nullptr;
    const char* namespaze=cls?api.classNamespace(cls):nullptr;
    if(!name||!namespaze||strcmp(name,"List`1")||strcmp(namespaze,"System.Collections.Generic")) return false;
    auto* object=static_cast<unsigned char*>(list);
    Ptr items{};
    int32_t size{};
    memcpy(&items,object+OutfitListItemsOffset,sizeof(items));
    memcpy(&size,object+OutfitListSizeOffset,sizeof(size));
    if(size<0||static_cast<size_t>(size)>limit) return false;
    if(!size) return true;
    if(!OutfitReadable(items)) return false;
    int64_t capacity{};
    memcpy(&capacity,static_cast<unsigned char*>(items)+OutfitArrayLengthOffset,sizeof(capacity));
    if(capacity<size||capacity>static_cast<int64_t>(limit)) return false;
    auto* data=static_cast<unsigned char*>(items)+OutfitArrayDataOffset;
    if(!OutfitReadable(data)) return false;
    result.reserve(static_cast<size_t>(size));
    for(int32_t i=0;i<size;++i) {
        Ptr value{};
        memcpy(&value,data+static_cast<size_t>(i)*sizeof(Ptr),sizeof(Ptr));
        result.push_back(value);
    }
    return true;
}

void LucaPublishApply() {
    std::vector<uint32_t> slots=lucaApply.originalLayout;
    // Prefer the live layout when the tree is readable; fall back to the
    // snapshot recorded at apply time.
    Ptr list{};
    if(lucaApplyApi.resolved&&!lucaApplyApi.faulted&&lucaApplyApi.getSlotLayout) {
        if(TryInvokeObject(lucaApplyApi.getSlotLayout,nullptr,nullptr,list)&&list) {
            std::vector<uint32_t> live;
            if(LucaReadUIntList(list,live,64)) slots=std::move(live);
        }
    }
    int32_t unlockedSlots=-1;
    if(lucaApplyApi.resolved&&!lucaApplyApi.faulted&&lucaApplyApi.getUnlockedSlotNum)
        TryInvokeValue(lucaApplyApi.getUnlockedSlotNum,nullptr,nullptr,unlockedSlots);
    luca.SetApplyMany(lucaApplyApi.resolved&&!lucaApplyApi.faulted&&!lucaApi.faulted,
        lucaApply.applied,lucaApply.appliedIds,lucaApply.appliedSlots,lucaApply.captured,
        std::move(slots),unlockedSlots,lucaApply.message,GetTickCount64());
}

bool EnsureLucaApply() {
    if(lucaApplyApi.initialized) return lucaApplyApi.resolved&&!lucaApplyApi.faulted;
    lucaApplyApi.initialized=true;
    try {
        Ptr game=FindImage("Assembly-CSharp.dll");
        if(!game) throw std::runtime_error("Assembly-CSharp.dll missing");
        Ptr planetTree=OutfitClass(game,"PlanetTree","GetCurEICPlanetTree");
        lucaApplyApi.getTree=Method(planetTree,"GetCurEICPlanetTree",
            "miHoYo.HYG.Entities.EICPlanetTree",{});
        OutfitSignature(lucaApplyApi.getTree,true,"miHoYo.HYG.Entities.EICPlanetTree",{});
        lucaApplyApi.getLucaData=Method(planetTree,"GetPlanetTreeLucaData",
            "System.Collections.Generic.List<miHoYo.HYG.Entities.LucaData>",{});
        OutfitSignature(lucaApplyApi.getLucaData,true,
            "System.Collections.Generic.List<miHoYo.HYG.Entities.LucaData>",{});
        lucaApplyApi.getSlotLayout=Method(planetTree,"GetLucaSlotLayout",
            "System.Collections.Generic.List<System.UInt32>",{});
        OutfitSignature(lucaApplyApi.getSlotLayout,true,
            "System.Collections.Generic.List<System.UInt32>",{});
        Ptr tree=OutfitClass(game,"EICPlanetTree","ApplySlotLucaBall");
        lucaApplyApi.applySlot=Method(tree,"ApplySlotLucaBall","System.Void",
            {"System.Int32","System.UInt32"});
        OutfitSignature(lucaApplyApi.applySlot,false,"System.Void",{"System.Int32","System.UInt32"});
        lucaApplyApi.lucaDataClass=OutfitClass(game,"LucaData","SlotIdx",true);
        lucaApplyApi.slotIdxOffset=InstanceField(lucaApplyApi.lucaDataClass,"SlotIdx",
            "System.Int32",sizeof(int32_t));
        lucaApplyApi.idOffset=InstanceField(lucaApplyApi.lucaDataClass,"Id",
            "System.UInt32",sizeof(uint32_t));
        lucaApplyApi.activateOffset=InstanceField(lucaApplyApi.lucaDataClass,"IsActivate",
            "System.Boolean",sizeof(bool));
        try {
            lucaApplyApi.treeDataListOffset=InstanceField(tree,"<LucaDataList>k__BackingField",
                "System.Collections.Generic.List<miHoYo.HYG.Entities.LucaData>",sizeof(Ptr));
        } catch(const std::exception&) { lucaApplyApi.treeDataListOffset=0; }
        try {
            lucaApplyApi.isSlotUnlocked=Method(planetTree,"IsLucaSlotUnlocked","System.Boolean",{"System.UInt32"});
            OutfitSignature(lucaApplyApi.isSlotUnlocked,true,"System.Boolean",{"System.UInt32"});
        } catch(const std::exception&) { lucaApplyApi.isSlotUnlocked=nullptr; }
        try {
            lucaApplyApi.getUnlockedSlotNum=Method(planetTree,"GetUnlockedLucaSlotNum","System.Int32",{});
            OutfitSignature(lucaApplyApi.getUnlockedSlotNum,true,"System.Int32",{});
        } catch(const std::exception&) { lucaApplyApi.getUnlockedSlotNum=nullptr; }
        try {
            lucaApplyApi.setLucaBall=Method(tree,"SetLucaBall","System.Void",{});
            OutfitSignature(lucaApplyApi.setLucaBall,false,"System.Void",{});
        } catch(const std::exception&) { lucaApplyApi.setLucaBall=nullptr; }
        try {
            lucaApplyApi.setLucaBallTemporary=Method(tree,"SetLucaBallTemporary","System.Boolean",
                {"System.Int32","System.UInt32"});
            OutfitSignature(lucaApplyApi.setLucaBallTemporary,false,"System.Boolean",{"System.Int32","System.UInt32"});
        } catch(const std::exception&) { lucaApplyApi.setLucaBallTemporary=nullptr; }
        auto treeFieldOffset=[&](const char* name,const char* type) -> size_t {
            Ptr iterator{};
            while(Ptr field=api.fields(tree,&iterator)) {
                if(strcmp(api.fieldName(field),name)) continue;
                if(strcmp(api.typeName(api.fieldType(field)),type)) continue;
                return api.fieldOffset(field);
            }
            return 0;
        };
        lucaApplyApi.tempGoOffset=treeFieldOffset("_tempGo","System.Collections.Generic.List<UnityEngine.GameObject>");
        lucaApplyApi.onBranchOffset=treeFieldOffset("_lucaOnBranch","System.Collections.Generic.List<miHoYo.HYG.Entities.Entity>");
        lucaApplyApi.tempSwapTargetOffset=treeFieldOffset("_lucaTempSwapTarget","System.Collections.Generic.Dictionary<System.Int32,System.UInt32>");
        lucaApplyApi.tempSwapSnapshotOffset=treeFieldOffset("_lucaTempSwapSnapshot","System.Collections.Generic.Dictionary<System.Int32,System.UInt32>");
        // LucaHeartData (equipped heart -> effect id -> planet environment). Optional:
        // the fruit-ball path still works when these bindings are missing.
        try {
            Ptr util=OutfitClass(game,"CsLucaHeartModuleUtil","get_LucaHeartData");
            lucaApplyApi.getHeart=Method(util,"get_LucaHeartData","miHoYo.HYG.LucaHeartData",{});
            OutfitSignature(lucaApplyApi.getHeart,true,"miHoYo.HYG.LucaHeartData",{});
            Ptr heartClass=OutfitClass(game,"LucaHeartData","ClientEquipLucaHeart");
            lucaApplyApi.heartClass=heartClass;
            lucaApplyApi.heartFind=Method(heartClass,"FindLucaHeartDataById",
                "miHoYo.HYG.SingleLucaHeartData",{"System.UInt32"});
            OutfitSignature(lucaApplyApi.heartFind,false,"miHoYo.HYG.SingleLucaHeartData",{"System.UInt32"});
            lucaApplyApi.heartEquip=Method(heartClass,"ClientEquipLucaHeart","System.Void",
                {"System.UInt32","System.UInt32"});
            OutfitSignature(lucaApplyApi.heartEquip,false,"System.Void",{"System.UInt32","System.UInt32"});
            lucaApplyApi.heartUnEquip=Method(heartClass,"ClientUnEquipLucaHeart","System.Void",{"System.UInt32"});
            OutfitSignature(lucaApplyApi.heartUnEquip,false,"System.Void",{"System.UInt32"});
            lucaApplyApi.heartEquippedIds=Method(heartClass,"GetEquippedLucaIds",
                "System.Collections.Generic.List<System.UInt32>",{});
            OutfitSignature(lucaApplyApi.heartEquippedIds,false,
                "System.Collections.Generic.List<System.UInt32>",{});
            lucaApplyApi.heartByEffect=Method(heartClass,"GetEquipedLucaByEffectId",
                "System.Collections.Generic.List<System.UInt32>",{"System.UInt32"});
            OutfitSignature(lucaApplyApi.heartByEffect,false,
                "System.Collections.Generic.List<System.UInt32>",{"System.UInt32"});
            try {
                lucaApplyApi.heartById=Method(heartClass,"GetLucaDataById",
                    "miHoYo.HYG.SingleLucaHeartData",{"System.Int32"});
                OutfitSignature(lucaApplyApi.heartById,false,
                    "miHoYo.HYG.SingleLucaHeartData",{"System.Int32"});
            } catch(const std::exception&) { lucaApplyApi.heartById=nullptr; }
            auto nameOffset=[&](Ptr cls,const char* name) -> size_t {
                Ptr iterator{};
                while(Ptr field=api.fields(cls,&iterator))
                    if(!strcmp(api.fieldName(field),name)) return api.fieldOffset(field);
                return 0;
            };
            lucaApplyApi.heartDatasOffset=InstanceField(heartClass,"_datas",
                "System.Collections.Generic.List<miHoYo.HYG.SingleLucaHeartData>",sizeof(Ptr));
            lucaApplyApi.heartExecuteOffset=InstanceField(heartClass,"EffectExecute",
                "miHoYo.HYG.LucaHeartEffectExecute",sizeof(Ptr));
            Ptr single=OutfitClass(game,"SingleLucaHeartData","ClientEquip");
            lucaApplyApi.singleClass=single;
            lucaApplyApi.singleIdOffset=nameOffset(single,"id");
            lucaApplyApi.singleSlotOffset=nameOffset(single,"slotIdx");
            lucaApplyApi.singleEquippedOffset=nameOffset(single,"bEquiped");
            lucaApplyApi.singleUnlockedOffset=nameOffset(single,"bUnlock");
            lucaApplyApi.singleIsPtPlayedOffset=nameOffset(single,"isPtPlayed");
            lucaApplyApi.singleCfgOffset=nameOffset(single,"cfg");
            lucaApplyApi.singleEffectCfgsOffset=nameOffset(single,"EffectCfgs");
            if(!lucaApplyApi.singleIdOffset||!lucaApplyApi.singleSlotOffset||
               !lucaApplyApi.singleEquippedOffset||!lucaApplyApi.singleUnlockedOffset)
                throw std::runtime_error("SingleLucaHeartData field layout missing");
            Ptr effectClass=OutfitClass(game,"LucaHeartEffectExecute","Execute");
            lucaApplyApi.heartExecute=Method(effectClass,"Execute","System.Void",{});
            OutfitSignature(lucaApplyApi.heartExecute,false,"System.Void",{});
            lucaApplyApi.heartEffectsDictOffset=nameOffset(effectClass,"_effectsDict");
            // ActivatedLucaHeartList is the scene-side "active Luca" id list the
            // effect controller reads (GameSceneAccessor -> GetActiveLucaIds).
            // The server notify path overwrites it before Execute(); the local
            // apply path has to do the same or no effect sees the new Luca.
            try {
                Ptr iterator{};
                while(Ptr field=api.fields(heartClass,&iterator)) {
                    if(strcmp(api.fieldName(field),"ActivatedLucaHeartList")) continue;
                    if(strcmp(api.typeName(api.fieldType(field)),
                              "System.Collections.Generic.List<System.UInt32>")) continue;
                    lucaApplyApi.heartActivatedOffset=api.fieldOffset(field);
                    break;
                }
                if(lucaApplyApi.heartActivatedOffset) {
                    Ptr liveHeart{};
                    if(!TryInvokeObject(lucaApplyApi.getHeart,nullptr,nullptr,liveHeart)||!liveHeart||
                       !OutfitReadable(liveHeart)) liveHeart=nullptr;
                    Ptr activated{};
                    if(liveHeart)
                        memcpy(&activated,static_cast<unsigned char*>(liveHeart)+lucaApplyApi.heartActivatedOffset,sizeof(activated));
                    Ptr listClass=activated&&OutfitReadable(activated)?api.objectClass(activated):nullptr;
                    if(listClass) {
                        try {
                            lucaApplyApi.heartListClear=Method(listClass,"Clear","System.Void",{});
                            OutfitSignature(lucaApplyApi.heartListClear,false,"System.Void",{});
                        } catch(const std::exception&) { lucaApplyApi.heartListClear=nullptr; }
                        try {
                            lucaApplyApi.heartListAdd=Method(listClass,"Add","System.Void",{"System.UInt32"});
                            OutfitSignature(lucaApplyApi.heartListAdd,false,"System.Void",{"System.UInt32"});
                        } catch(const std::exception&) { lucaApplyApi.heartListAdd=nullptr; }
                    }
                }
            } catch(const std::exception&) { lucaApplyApi.heartActivatedOffset=0; }
            Log("[LUCA] Heart bindings resolved: ClientEquipLucaHeart + Execute + SingleLucaHeartData offsets id=0x%zx slot=0x%zx eq=0x%zx unlock=0x%zx cfg=0x%zx activated=0x%zx clear=%p add=%p",
                lucaApplyApi.singleIdOffset,lucaApplyApi.singleSlotOffset,lucaApplyApi.singleEquippedOffset,
                lucaApplyApi.singleUnlockedOffset,lucaApplyApi.singleCfgOffset,lucaApplyApi.heartActivatedOffset,
                lucaApplyApi.heartListClear,lucaApplyApi.heartListAdd);
        } catch(const std::exception& e) {
            lucaApplyApi.heartError=e.what();
            lucaApplyApi.getHeart=nullptr;
            Log("[LUCA] Heart bindings unavailable: %s",e.what());
        }
        lucaApplyApi.resolved=true;
        lucaApplyApi.faulted=false;
        lucaApply.message="Ready; apply edits the local planet tree only";
        Log("[LUCA] Apply bindings resolved: ApplySlotLucaBall + PlanetTree.LucaDataList");
    } catch(const std::exception& e) {
        lucaApplyApi.resolved=false;
        lucaApplyApi.error=e.what();
        lucaApply.message=std::string("Luca apply unavailable: ")+e.what();
        Log("[LUCA] Apply bindings unavailable: %s",e.what());
    }
    return lucaApplyApi.resolved;
}

// Reads the live planet tree's slot layout plus per-slot LucaData entries.
bool LucaReadTreeState(Ptr tree,std::vector<uint32_t>& layout,std::vector<LucaSlotInfo>& infos) {
    layout.clear();
    infos.clear();
    if(!tree) return false;
    bool layoutOk=false;
    if(lucaApplyApi.getSlotLayout) {
        Ptr list{};
        if(TryInvokeObject(lucaApplyApi.getSlotLayout,nullptr,nullptr,list)&&list)
            layoutOk=LucaReadUIntList(list,layout,64);
    }
    Ptr dataList{};
    if(TryInvokeObject(lucaApplyApi.getLucaData,nullptr,nullptr,dataList)&&dataList) {
        std::vector<Ptr> items;
        if(LucaReadObjectList(dataList,items,64)) {
            for(Ptr item:items) {
                if(!item||!OutfitReadable(item)) continue;
                if(api.objectClass(item)!=lucaApplyApi.lucaDataClass) continue;
                auto* bytes=static_cast<unsigned char*>(item);
                LucaSlotInfo info{};
                memcpy(&info.slot,bytes+lucaApplyApi.slotIdxOffset,sizeof(info.slot));
                memcpy(&info.id,bytes+lucaApplyApi.idOffset,sizeof(info.id));
                memcpy(&info.active,bytes+lucaApplyApi.activateOffset,sizeof(info.active));
                info.object=item;
                infos.push_back(info);
            }
        }
    }
    if(!layoutOk&&!infos.empty()) {
        int32_t maxSlot=-1;
        for(const auto& info:infos) if(info.slot>maxSlot) maxSlot=info.slot;
        if(maxSlot>=0&&maxSlot<64) {
            layout.assign(static_cast<size_t>(maxSlot+1),0);
            for(const auto& info:infos)
                if(info.slot>=0&&info.slot<64) layout[static_cast<size_t>(info.slot)]=info.id;
            layoutOk=true;
        }
    }
    return layoutOk||!infos.empty();
}

bool LucaLayoutContains(const std::vector<uint32_t>& layout,int32_t slot,uint32_t id) {
    return slot>=0&&static_cast<size_t>(slot)<layout.size()&&layout[static_cast<size_t>(slot)]==id;
}

bool LucaDataContains(const std::vector<LucaSlotInfo>& infos,int32_t slot,uint32_t id) {
    for(const auto& info:infos)
        if(info.slot==slot&&info.id==id&&info.active) return true;
    return false;
}

void PublishLucaApplyFault() {
    lucaApplyApi.faulted=true;
    lucaApplyApi.resolved=false;
    lucaApply.message="Luca apply native access fault; feature stopped";
    luca.MarkApplyFaulted(lucaApply.message,GetTickCount64());
}

// ---- Luca heart (planet environment / river) helpers -----------------------
// The planet river/water is driven by the LucaHeartData runtime state (equipped
// LucaHeart entries + their Excel effect cfg -> LucaHeartEffectExecute table),
// not by the fruit ball on the tree. Everything below calls the game's own
// local client methods; nothing is sent to the server.

struct LucaHeartEntry {
    Ptr object{};
    uint32_t id{};
    uint32_t slot{};
    bool equipped{};
    bool unlocked{};
    bool isPtPlayed{};
    Ptr cfg{};
};

bool LucaHeartReady() {
    return EnsureLucaApply()&&!lucaApplyApi.faulted&&lucaApplyApi.getHeart&&lucaApplyApi.heartEquip;
}

Ptr LucaReadHeart() {
    Ptr heart{};
    if(lucaApplyApi.getHeart&&TryInvokeObject(lucaApplyApi.getHeart,nullptr,nullptr,heart)&&heart&&OutfitReadable(heart))
        return heart;
    return nullptr;
}

bool LucaReadHeartDataList(Ptr heart,std::vector<LucaHeartEntry>& out,size_t limit) {
    out.clear();
    if(!heart||!lucaApplyApi.heartDatasOffset) return false;
    Ptr list{};
    memcpy(&list,static_cast<unsigned char*>(heart)+lucaApplyApi.heartDatasOffset,sizeof(list));
    std::vector<Ptr> items;
    if(!LucaReadObjectList(list,items,limit)) return false;
    for(Ptr item:items) {
        if(!item||!OutfitReadable(item)) continue;
        if(lucaApplyApi.singleClass&&api.objectClass(item)!=lucaApplyApi.singleClass) continue;
        auto* bytes=static_cast<unsigned char*>(item);
        LucaHeartEntry entry{};
        entry.object=item;
        memcpy(&entry.id,bytes+lucaApplyApi.singleIdOffset,sizeof(entry.id));
        memcpy(&entry.slot,bytes+lucaApplyApi.singleSlotOffset,sizeof(entry.slot));
        memcpy(&entry.equipped,bytes+lucaApplyApi.singleEquippedOffset,sizeof(entry.equipped));
        memcpy(&entry.unlocked,bytes+lucaApplyApi.singleUnlockedOffset,sizeof(entry.unlocked));
        if(lucaApplyApi.singleIsPtPlayedOffset)
            memcpy(&entry.isPtPlayed,bytes+lucaApplyApi.singleIsPtPlayedOffset,sizeof(entry.isPtPlayed));
        if(lucaApplyApi.singleCfgOffset)
            memcpy(&entry.cfg,bytes+lucaApplyApi.singleCfgOffset,sizeof(entry.cfg));
        out.push_back(entry);
    }
    return true;
}

LucaHeartEntry* LucaFindHeartEntry(std::vector<LucaHeartEntry>& entries,uint32_t id) {
    for(auto& entry:entries) if(entry.id==id) return &entry;
    return nullptr;
}

bool LucaHeartReadEquipped(Ptr heart,std::vector<uint32_t>& ids) {
    ids.clear();
    if(!heart||!lucaApplyApi.heartEquippedIds) return false;
    Ptr list{};
    if(!TryInvokeObject(lucaApplyApi.heartEquippedIds,heart,nullptr,list)||!list) return false;
    return LucaReadUIntList(list,ids,64);
}

bool LucaHeartReadByEffect(Ptr heart,uint32_t effectId,std::vector<uint32_t>& ids) {
    ids.clear();
    if(!heart||!lucaApplyApi.heartByEffect) return false;
    uint32_t arg=effectId;
    Ptr args[]={&arg};
    Ptr list{};
    if(!TryInvokeObject(lucaApplyApi.heartByEffect,heart,args,list)||!list) return false;
    return LucaReadUIntList(list,ids,64);
}

std::string LucaJoinIds(const std::vector<uint32_t>& ids) {
    std::string joined;
    for(size_t i=0;i<ids.size();++i) {
        if(i) joined+=", ";
        joined+=std::to_string(ids[i]);
    }
    return joined;
}

// Calls Execute() on the heart's effect controller: fires event 0x864 and
// starts the engine coroutine that un-applies the old effect and applies the
// equipped ones in the planet scene.
bool LucaHeartRunExecute(Ptr heart) {
    if(!heart||!lucaApplyApi.heartExecute||!lucaApplyApi.heartExecuteOffset) return false;
    Ptr effect{};
    memcpy(&effect,static_cast<unsigned char*>(heart)+lucaApplyApi.heartExecuteOffset,sizeof(effect));
    if(!effect||!OutfitReadable(effect)) return false;
    Ptr ignored{};
    return TryInvokeObject(lucaApplyApi.heartExecute,effect,nullptr,ignored);
}

Ptr LucaHeartActivatedList(Ptr heart) {
    if(!heart||!lucaApplyApi.heartActivatedOffset||!OutfitReadable(heart)) return nullptr;
    Ptr list{};
    memcpy(&list,static_cast<unsigned char*>(heart)+lucaApplyApi.heartActivatedOffset,sizeof(list));
    return list&&OutfitReadable(list)?list:nullptr;
}

bool LucaHeartReadActivated(Ptr heart,std::vector<uint32_t>& ids) {
    ids.clear();
    Ptr list=LucaHeartActivatedList(heart);
    if(!list) return false;
    return LucaReadUIntList(list,ids,64);
}

// Rewrites LucaHeartData.ActivatedLucaHeartList in place. Managed
// Clear()/Add(uint) first; direct List<T> backing-buffer write as fallback.
// Returns "managed", "direct" or an error tag in how.
bool LucaHeartSetActivated(Ptr heart,const std::vector<uint32_t>& ids,std::string& how) {
    how.clear();
    if(ids.size()>64) { how="too-many"; return false; }
    Ptr list=LucaHeartActivatedList(heart);
    if(!list) { how="list-null"; return false; }
    if(!lucaApplyApi.heartListClear||!lucaApplyApi.heartListAdd) {
        Ptr listClass=api.objectClass(list);
        if(listClass) {
            if(!lucaApplyApi.heartListClear) try {
                Ptr method=Method(listClass,"Clear","System.Void",{});
                OutfitSignature(method,false,"System.Void",{});
                lucaApplyApi.heartListClear=method;
            } catch(const std::exception&) {}
            if(!lucaApplyApi.heartListAdd) try {
                Ptr method=Method(listClass,"Add","System.Void",{"System.UInt32"});
                OutfitSignature(method,false,"System.Void",{"System.UInt32"});
                lucaApplyApi.heartListAdd=method;
            } catch(const std::exception&) {}
        }
    }
    bool managed=false;
    if(lucaApplyApi.heartListClear&&lucaApplyApi.heartListAdd) {
        Ptr ignored{};
        managed=TryInvokeObject(lucaApplyApi.heartListClear,list,nullptr,ignored);
        for(size_t i=0;managed&&i<ids.size();++i) {
            uint32_t value=ids[i];
            Ptr args[]={&value};
            managed=TryInvokeObject(lucaApplyApi.heartListAdd,list,args,ignored);
        }
        if(managed) {
            std::vector<uint32_t> readback;
            if(LucaHeartReadActivated(heart,readback)&&readback==ids) { how="managed"; return true; }
            managed=false;
        }
    }
    auto* object=static_cast<unsigned char*>(list);
    Ptr items{};
    int32_t size{};
    memcpy(&items,object+OutfitListItemsOffset,sizeof(items));
    memcpy(&size,object+OutfitListSizeOffset,sizeof(size));
    int32_t wanted=static_cast<int32_t>(ids.size());
    if(!items||!OutfitReadable(items)||size<0||size>64) { how="direct-bad-list"; return false; }
    int64_t capacity{};
    memcpy(&capacity,static_cast<unsigned char*>(items)+OutfitArrayLengthOffset,sizeof(capacity));
    if(capacity<wanted||capacity>64) { how="direct-no-capacity"; return false; }
    if(wanted) {
        auto* data=static_cast<unsigned char*>(items)+OutfitArrayDataOffset;
        if(!OutfitReadable(data)) { how="direct-bad-data"; return false; }
        for(int32_t i=0;i<wanted;++i)
            memcpy(data+static_cast<size_t>(i)*sizeof(uint32_t),&ids[static_cast<size_t>(i)],sizeof(uint32_t));
    }
    memcpy(object+OutfitListSizeOffset,&wanted,sizeof(wanted));
    std::vector<uint32_t> readback;
    if(LucaHeartReadActivated(heart,readback)&&readback==ids) { how="direct"; return true; }
    how="readback-mismatch";
    return false;
}

bool LucaHeartUnequip(Ptr heart,uint32_t id) {
    if(!lucaApplyApi.heartUnEquip) return false;
    uint32_t arg=id;
    Ptr args[]={&arg};
    Ptr ignored{};
    bool ok=TryInvokeObject(lucaApplyApi.heartUnEquip,heart,args,ignored);
    Log("[LUCA] heart unequip id=%u ok=%d",id,ok?1:0);
    return ok;
}

bool LucaHeartEquip(Ptr heart,uint32_t id,uint32_t slot) {
    if(!lucaApplyApi.heartEquip) return false;
    uint32_t idArg=id; uint32_t slotArg=slot;
    Ptr args[]={&idArg,&slotArg};
    Ptr ignored{};
    bool ok=TryInvokeObject(lucaApplyApi.heartEquip,heart,args,ignored);
    Log("[LUCA] heart equip call id=%u slot=%u ok=%d",id,slot,ok?1:0);
    return ok;
}

// Applies a Luca heart locally at the given slot (matching the fruit slot on
// the planet tree). The heart that previously occupied that slot is unequipped
// so the planet's main environment effect switches to this Luca.
bool LucaHeartApply(uint32_t id,uint32_t slot,std::string& note) {
    if(!LucaHeartReady()) { note="heart bindings unavailable"; return false; }
    Ptr heart=LucaReadHeart();
    if(!heart) { note="LucaHeartData unavailable in this scene"; return false; }
    std::vector<LucaHeartEntry> entries;
    if(!LucaReadHeartDataList(heart,entries,256)||entries.empty()) {
        note="LucaHeartData list unreadable";
        return false;
    }
    std::vector<uint32_t> equippedBefore;
    LucaHeartReadEquipped(heart,equippedBefore);
    // Snapshot every heart entry's state once, before the first local change,
    // so Restore puts back exactly what the game had.
    if(!lucaApply.heartApplied) {
        lucaApply.heartOriginalEquipped=equippedBefore;
        lucaApply.heartOriginalSnaps.clear();
        for(const auto& entry:entries)
            lucaApply.heartOriginalSnaps.push_back({entry.id,entry.slot,entry.equipped,entry.unlocked,entry.isPtPlayed});
    }
    LucaHeartEntry* target=LucaFindHeartEntry(entries,id);
    Log("[LUCA] heart apply id=%u slot=%u entries=%zu equippedBefore=[%s] target=%s",
        id,slot,entries.size(),LucaJoinIds(equippedBefore).c_str(),target?"present":"missing");
    if(!target) {
        note="this Luca has no heart entry in LucaHeartData";
        return false;
    }
    // Unlock the entry locally if the account has not unlocked it.
    if(!target->unlocked) {
        bool unlocked=true;
        memcpy(static_cast<unsigned char*>(target->object)+lucaApplyApi.singleUnlockedOffset,&unlocked,sizeof(unlocked));
        Log("[LUCA] heart id=%u bUnlock set locally (was 0)",id);
    }
    // Keep every other equipped heart in place so the tree detail UI still
    // shows all of the player's equipped Luca. Only free the target slot when
    // another heart currently occupies the exact same slot.
    for(const auto& entry:entries) {
        if(entry.id==id||!entry.equipped) continue;
        if(entry.slot!=slot) continue;
        LucaHeartUnequip(heart,entry.id);
    }
    // Equip the requested heart in that slot (also moves it if it was in
    // another slot).
    if(!target->equipped||target->slot!=slot) LucaHeartEquip(heart,id,slot);
    // The scene-side effect controller and the detail UI read
    // ActivatedLucaHeartList (what the server notify would carry). Keep every
    // other equipped heart in the list and append the requested one last so
    // its effect wins; Restore puts the snapshotted list back.
    std::string activatedNote;
    if(lucaApplyApi.heartActivatedOffset) {
        std::vector<uint32_t> activatedBefore;
        if(LucaHeartReadActivated(heart,activatedBefore)&&!lucaApply.heartOriginalActivatedCaptured) {
            lucaApply.heartOriginalActivated=activatedBefore;
            lucaApply.heartOriginalActivatedCaptured=true;
        }
        std::vector<uint32_t> wanted;
        if(!LucaHeartReadEquipped(heart,wanted)||wanted.empty()) wanted=lucaApply.heartOriginalEquipped;
        wanted.erase(std::remove(wanted.begin(),wanted.end(),id),wanted.end());
        wanted.push_back(id);
        std::string how;
        bool set=LucaHeartSetActivated(heart,wanted,how);
        std::vector<uint32_t> activatedAfter;
        LucaHeartReadActivated(heart,activatedAfter);
        activatedNote=" activated=["+LucaJoinIds(activatedAfter)+"]("+how+(set?"":"!")+")";
        Log("[LUCA] heart activated list set=%d how=%s ids=[%s]",set?1:0,how.c_str(),
            LucaJoinIds(activatedAfter).c_str());
    }
    // Refresh the planet environment through the game's own coroutine trigger.
    bool executed=LucaHeartRunExecute(heart);
    // Readback.
    std::vector<uint32_t> equippedAfter;
    LucaHeartReadEquipped(heart,equippedAfter);
    std::vector<LucaHeartEntry> after;
    LucaReadHeartDataList(heart,after,256);
    LucaHeartEntry* check=LucaFindHeartEntry(after,id);
    bool confirmed=check&&check->equipped&&check->slot==slot;
    lucaApply.heartApplied=true;
    lucaApply.heartAppliedId=id;
    if(std::find(lucaApply.heartAppliedIds.begin(),lucaApply.heartAppliedIds.end(),id)==lucaApply.heartAppliedIds.end())
        lucaApply.heartAppliedIds.push_back(id);
    note=std::string("heart equipped=")+(confirmed?"confirmed":"not confirmed")+
        " slot="+std::to_string(slot)+" executed="+(executed?"yes":"no")+
        " equipped=["+LucaJoinIds(equippedAfter)+"]"+activatedNote;
    Log("[LUCA] heart result id=%u slot=%u confirmed=%d executed=%d equippedAfter=[%s]",
        id,slot,confirmed?1:0,executed?1:0,LucaJoinIds(equippedAfter).c_str());
    return confirmed;
}

void LucaHeartRestore(std::string& note) {
    note.clear();
    if(!lucaApply.heartApplied&&!lucaApply.heartAppliedId) return;
    if(!LucaHeartReady()) { note="heart bindings unavailable"; return; }
    Ptr heart=LucaReadHeart();
    if(!heart) { note="LucaHeartData unavailable"; return; }
    std::vector<LucaHeartEntry> entries;
    LucaReadHeartDataList(heart,entries,256);
    std::vector<uint32_t> equippedNow;
    LucaHeartReadEquipped(heart,equippedNow);
    // Unequip any heart that is equipped now but was not equipped originally.
    for(uint32_t id:equippedNow) {
        bool wasOriginal=false;
        for(uint32_t orig:lucaApply.heartOriginalEquipped) if(orig==id) wasOriginal=true;
        if(!wasOriginal) LucaHeartUnequip(heart,id);
    }
    // Put every snapshotted entry back: re-equip originally equipped hearts at
    // their original slot, restore the unlock flag bytes.
    for(const auto& snap:lucaApply.heartOriginalSnaps) {
        LucaHeartEntry* entry=LucaFindHeartEntry(entries,snap.id);
        if(!entry) continue;
        if(entry->unlocked!=snap.unlocked) {
            uint8_t value=snap.unlocked?1:0;
            memcpy(static_cast<unsigned char*>(entry->object)+lucaApplyApi.singleUnlockedOffset,&value,sizeof(value));
        }
        if(snap.equipped&&(!entry->equipped||entry->slot!=snap.slot)) {
            if(!entry->unlocked) {
                bool unlocked=true;
                memcpy(static_cast<unsigned char*>(entry->object)+lucaApplyApi.singleUnlockedOffset,&unlocked,sizeof(unlocked));
            }
            LucaHeartEquip(heart,snap.id,snap.slot);
            // ClientEquip marks unlocked? keep the snapshotted unlock value.
            uint8_t value=snap.unlocked?1:0;
            memcpy(static_cast<unsigned char*>(entry->object)+lucaApplyApi.singleUnlockedOffset,&value,sizeof(value));
        }
    }
    // Put ActivatedLucaHeartList back before re-running the effect controller.
    std::string activatedNote;
    if(lucaApplyApi.heartActivatedOffset&&lucaApply.heartOriginalActivatedCaptured) {
        std::string how;
        bool set=LucaHeartSetActivated(heart,lucaApply.heartOriginalActivated,how);
        std::vector<uint32_t> activatedAfter;
        LucaHeartReadActivated(heart,activatedAfter);
        activatedNote=" activated=["+LucaJoinIds(activatedAfter)+"]("+how+(set?"":"!")+")";
        Log("[LUCA] heart activated list restore=%d how=%s ids=[%s]",set?1:0,how.c_str(),
            LucaJoinIds(activatedAfter).c_str());
    }
    bool executed=LucaHeartRunExecute(heart);
    lucaApply.heartOriginalActivatedCaptured=false;
    std::vector<uint32_t> equippedAfter;
    LucaHeartReadEquipped(heart,equippedAfter);
    bool restored=equippedAfter.size()==lucaApply.heartOriginalEquipped.size();
    if(restored) {
        for(uint32_t id:lucaApply.heartOriginalEquipped) {
            bool found=false;
            for(uint32_t e:equippedAfter) if(e==id) found=true;
            if(!found) { restored=false; break; }
        }
    }
    note=std::string("heart restored=")+(restored?"confirmed":"not confirmed")+
        " executed="+(executed?"yes":"no")+" equipped=["+LucaJoinIds(equippedAfter)+"]"+activatedNote;
    Log("[LUCA] heart restore restored=%d executed=%d equippedAfter=[%s]",
        restored?1:0,executed?1:0,LucaJoinIds(equippedAfter).c_str());
    lucaApply.heartApplied=false;
    lucaApply.heartAppliedId=0;
    lucaApply.heartAppliedIds.clear();
    lucaApply.heartOriginalEquipped.clear();
    lucaApply.heartOriginalSnaps.clear();
}

// Applies one fruit to one slot on the planet tree. Returns 1 when the tree
// confirmed it via ApplySlotLucaBall, 2 when confirmed after a local
// LucaDataList edit, 0 when it did not take.
int ApplyOneLucaSlot(Ptr tree,uint32_t id,int32_t targetSlot,std::string& failure) {
    int32_t slotArg=targetSlot;
    uint32_t idArg=id;
    Ptr args[]={&slotArg,&idArg};
    Ptr ignored{};
    std::vector<uint32_t> layout;
    std::vector<LucaSlotInfo> infos;
    LucaReadTreeState(tree,layout,infos);
    bool called=TryInvokeObject(lucaApplyApi.applySlot,tree,args,ignored);
    std::vector<uint32_t> afterLayout;
    std::vector<LucaSlotInfo> afterInfos;
    bool afterOk=LucaReadTreeState(tree,afterLayout,afterInfos);
    bool confirmed=called&&afterOk&&
        (LucaLayoutContains(afterLayout,targetSlot,id)||LucaDataContains(afterInfos,targetSlot,id));
    bool ballCalled=false;
    bool patchedList=false;
    bool temporaryCalled=false;
    if(!confirmed&&called) {
        // ApplySlotLucaBall only rebuilds the visible ball object. The tree's
        // LucaDataList / slot layout is refreshed by SetLucaBall, which walks
        // the list and (re)creates a ball per slot. Run it now so the change
        // is visible both in the 3D scene and in readback.
        if(lucaApplyApi.setLucaBallTemporary) {
            Ptr boolBox{};
            temporaryCalled=TryInvokeObject(lucaApplyApi.setLucaBallTemporary,tree,args,boolBox);
            bool temporaryResult=false;
            if(temporaryCalled&&boolBox) {
                memcpy(&temporaryResult,api.unbox(boolBox),sizeof(temporaryResult));
                Log("[LUCA] SetLucaBallTemporary slot=%d id=%u returned=%d",targetSlot,id,temporaryResult?1:0);
            }
        }
        if(lucaApplyApi.setLucaBall) {
            Ptr voidResult{};
            ballCalled=TryInvokeObject(lucaApplyApi.setLucaBall,tree,nullptr,voidResult);
        }
        afterOk=LucaReadTreeState(tree,afterLayout,afterInfos);
        confirmed=called&&afterOk&&
            (LucaLayoutContains(afterLayout,targetSlot,id)||LucaDataContains(afterInfos,targetSlot,id));
        if(!confirmed&&lucaApplyApi.treeDataListOffset) {
            // Last-resort local edit: point this slot's LucaData at the new id
            // inside the tree's own managed list, then let SetLucaBall /
            // ApplySlotLucaBall rebuild the visible balls from that list.
            auto* bytes=static_cast<unsigned char*>(tree);
            Ptr list{};
            memcpy(&list,bytes+lucaApplyApi.treeDataListOffset,sizeof(list));
            if(list&&OutfitReadable(list)) {
                Ptr chosen{};
                for(const auto& info:afterInfos) {
                    if(info.object&&info.slot==targetSlot) { chosen=info.object; break; }
                }
                for(const auto& info:infos) {
                    if(chosen) break;
                    if(info.object&&info.slot==targetSlot) { chosen=info.object; break; }
                }
                if(!chosen) {
                    Log("[LUCA] apply id=%u slot=%d has no LucaData entry to patch; skipped fallback patch",id,targetSlot);
                }
                if(chosen) {
                    bool known=false;
                    for(const auto& entry:lucaApply.patchedEntries)
                        if(entry.object==chosen) { known=true; break; }
                    if(!known) {
                        // Record the entry's original values once so restore can
                        // put them back.
                        LucaPatchedEntry original{};
                        original.object=chosen;
                        memcpy(&original.originalSlot,static_cast<unsigned char*>(chosen)+lucaApplyApi.slotIdxOffset,sizeof(original.originalSlot));
                        memcpy(&original.originalId,static_cast<unsigned char*>(chosen)+lucaApplyApi.idOffset,sizeof(original.originalId));
                        memcpy(&original.originalActive,static_cast<unsigned char*>(chosen)+lucaApplyApi.activateOffset,sizeof(original.originalActive));
                        lucaApply.patchedEntries.push_back(original);
                    }
                    memcpy(static_cast<unsigned char*>(chosen)+lucaApplyApi.slotIdxOffset,
                        &targetSlot,sizeof(targetSlot));
                    memcpy(static_cast<unsigned char*>(chosen)+lucaApplyApi.idOffset,&id,sizeof(id));
                    bool active=true;
                    memcpy(static_cast<unsigned char*>(chosen)+lucaApplyApi.activateOffset,
                        &active,sizeof(active));
                    patchedList=true;
                }
                if(patchedList) {
                    Log("[LUCA] apply id=%u slot=%d patched LucaDataList entry (local only)",id,targetSlot);
                    if(lucaApplyApi.setLucaBall) {
                        Ptr voidResult{};
                        TryInvokeObject(lucaApplyApi.setLucaBall,tree,nullptr,voidResult);
                    }
                    if(lucaApplyApi.applySlot)
                        TryInvokeObject(lucaApplyApi.applySlot,tree,args,ignored);
                    afterOk=LucaReadTreeState(tree,afterLayout,afterInfos);
                    confirmed=afterOk&&
                        (LucaLayoutContains(afterLayout,targetSlot,id)||LucaDataContains(afterInfos,targetSlot,id));
                }
            }
        }
    }
    Log("[LUCA] apply id=%u slot=%d called=%d temp=%d setBall=%d patched=%d confirmed=%d layout=%zu",
        id,targetSlot,called?1:0,temporaryCalled?1:0,ballCalled?1:0,patchedList?1:0,confirmed?1:0,afterLayout.size());
    if(confirmed) return patchedList?2:1;
    if(patchedList) failure="LucaDataList patched locally but readback did not confirm the fruit";
    else if(called&&ballCalled) failure="ApplySlotLucaBall + SetLucaBall called but the planet tree did not confirm the fruit";
    else if(called) failure="ApplySlotLucaBall called but the planet tree did not confirm the fruit";
    else failure="ApplySlotLucaBall call failed";
    return 0;
}

void ApplyLucaCore(const std::vector<uint32_t>& requested) {
    if(!EnsureLucaApply()||lucaApplyApi.faulted) {
        lucaApply.message=lucaApplyApi.error.empty()?lucaApply.message:lucaApplyApi.error;
        LucaPublishApply();
        return;
    }
    std::vector<uint32_t> ids;
    for(uint32_t id:requested) {
        if(!ValidLucaId(id)) continue;
        if(std::find(ids.begin(),ids.end(),id)==ids.end()) ids.push_back(id);
    }
    if(ids.empty()) {
        lucaApply.message="Invalid Luca id";
        LucaPublishApply();
        return;
    }
    ThreadScope scope(InLuca);
    if(!scope.entered) return;
    Ptr tree{};
    if(!TryInvokeObject(lucaApplyApi.getTree,nullptr,nullptr,tree)||!tree) {
        lucaApply.message="No planet tree in the current scene; go to your planet first";
        LucaPublishApply();
        return;
    }
    std::vector<uint32_t> layout;
    std::vector<LucaSlotInfo> infos;
    bool readable=LucaReadTreeState(tree,layout,infos);
    if(!readable) {
        lucaApply.message="Planet tree Luca state could not be read; nothing changed";
        LucaPublishApply();
        return;
    }
    if(!lucaApply.captured) {
        if(!layout.empty()) {
            lucaApply.originalLayout=layout;
            lucaApply.captured=true;
        } else {
            lucaApply.message="Original slot layout is empty; restore snapshot not captured";
        }
    }
    int32_t unlockedSlots=-1;
    if(lucaApplyApi.getUnlockedSlotNum)
        TryInvokeValue(lucaApplyApi.getUnlockedSlotNum,nullptr,nullptr,unlockedSlots);
    // The selection must fit inside the slots the account has unlocked: fruits
    // already on the tree occupy their slot, the rest need a free unlocked
    // one. Refuse the whole request instead of silently overfilling.
    {
        size_t freeUnlocked=0, neededNew=0;
        if(!LucaSelectionFitsSlots(layout,unlockedSlots,ids,freeUnlocked,neededNew)) {
            char text[200]{};
            sprintf_s(text,"Not enough unlocked Luca slots: selected %zu new fruit(s), only %zu free unlocked slot(s) (tree has %zu total slots); nothing changed",
                neededNew,freeUnlocked,layout.size());
            lucaApply.message=text;
            LucaPublishApply();
            return;
        }
    }
    // Plan one distinct slot per selected fruit: keep a fruit that already
    // sits in a slot, fill empty slots (preferring unlocked ones), and refuse
    // the whole request when the tree has fewer slots than the selection.
    struct LucaAssignment { uint32_t id; int32_t slot; };
    std::vector<LucaAssignment> plan;
    bool enough=true;
    if(layout.empty()) {
        if(ids.size()==1) plan.push_back({ids[0],0});
        else enough=false;
    } else {
        std::vector<bool> taken(layout.size(),false);
        size_t emptyLimit=unlockedSlots>0
            ?std::min<size_t>(layout.size(),static_cast<size_t>(unlockedSlots))
            :layout.size();
        for(uint32_t id:ids) {
            int32_t found=-1;
            for(size_t i=0;i<layout.size();++i) {
                if(!taken[i]&&layout[i]==id) { found=static_cast<int32_t>(i); break; }
            }
            if(found<0) {
                for(size_t i=0;i<emptyLimit;++i) {
                    if(!taken[i]&&layout[i]==0) { found=static_cast<int32_t>(i); break; }
                }
            }
            if(found<0) {
                for(size_t i=emptyLimit;i<layout.size();++i) {
                    if(!taken[i]&&layout[i]==0) { found=static_cast<int32_t>(i); break; }
                }
            }
            if(found<0) { enough=false; break; }
            taken[static_cast<size_t>(found)]=true;
            plan.push_back({id,found});
        }
    }
    if(!enough) {
        char text[160]{};
        sprintf_s(text,"Not enough planet tree Luca slots for %zu selected fruit(s) (tree has %zu slots); nothing changed",
            ids.size(),layout.size());
        lucaApply.message=text;
        LucaPublishApply();
        return;
    }
    std::vector<uint32_t> appliedIds;
    std::vector<int32_t> appliedSlots;
    std::vector<std::string> failures;
    unsigned patchModeCount{};
    for(const auto& item:plan) {
        std::string failure;
        int mode=ApplyOneLucaSlot(tree,item.id,item.slot,failure);
        if(mode) {
            appliedIds.push_back(item.id);
            appliedSlots.push_back(item.slot);
            if(mode==2) ++patchModeCount;
        } else {
            failures.push_back(std::to_string(item.id)+": "+failure);
        }
    }
    lucaApply.applied=!appliedIds.empty();
    lucaApply.appliedIds=appliedIds;
    lucaApply.appliedSlots=appliedSlots;
    lucaApply.appliedId=appliedIds.empty()?0:appliedIds.front();
    lucaApply.appliedSlot=appliedSlots.empty()?-1:appliedSlots.front();
    if(appliedIds.empty()) {
        lucaApply.message=failures.empty()?"ApplySlotLucaBall call failed":failures.front();
    } else {
        lucaApply.message="Local Luca applied";
        if(appliedIds.size()>1) lucaApply.message+=" x"+std::to_string(appliedIds.size());
        lucaApply.message+=" (client-only; not sent to the server)";
        if(patchModeCount)
            lucaApply.message+=" - "+std::to_string(patchModeCount)+" slot(s) used the local LucaDataList fallback (verify in-game)";
        if(!failures.empty()) {
            lucaApply.message+=" - failed "+std::to_string(failures.size())+"/"+std::to_string(plan.size())+": ";
            for(size_t i=0;i<failures.size();++i) {
                if(i) lucaApply.message+="; ";
                lucaApply.message+=failures[i];
            }
        }
    }
    if(!appliedIds.empty()) {
        // Drive the planet environment (river/water) by equipping each heart in
        // the game's local LucaHeartData and re-running its effect controller.
        std::string lastHeartNote;
        bool heartOk=true;
        for(size_t i=0;i<appliedIds.size();++i) {
            std::string note;
            bool ok=false;
            try { ok=LucaHeartApply(appliedIds[i],static_cast<uint32_t>(appliedSlots[i]),note); }
            catch(const std::exception& e) { note=std::string("heart apply exception: ")+e.what(); }
            heartOk=heartOk&&ok;
            if(!note.empty()) lastHeartNote=note;
        }
        std::string heartNote=lastHeartNote;
        if(appliedIds.size()>1&&!lastHeartNote.empty())
            heartNote="hearts equipped="+std::string(heartOk?"confirmed":"not confirmed")+" ("+
                std::to_string(appliedIds.size())+") "+lastHeartNote;
        if(!heartNote.empty()) lucaApply.message+=" | "+heartNote;
    }
    std::vector<uint32_t> afterLayout;
    std::vector<LucaSlotInfo> afterInfos;
    LucaReadTreeState(tree,afterLayout,afterInfos);
    luca.SetApplyMany(true,lucaApply.applied,lucaApply.appliedIds,lucaApply.appliedSlots,
        lucaApply.captured,afterLayout.empty()?layout:afterLayout,unlockedSlots,lucaApply.message,GetTickCount64());
}

unsigned GuardApplyLuca(const std::vector<uint32_t>& ids) {
    __try { ApplyLucaCore(ids); return 0; }
    __except(OutfitIsFatal(GetExceptionCode())?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) {
        unsigned code=GetExceptionCode();
        PublishLucaApplyFault();
        return code;
    }
}

void RestoreLucaCore() {
    if(!EnsureLucaApply()||lucaApplyApi.faulted) {
        lucaApply.message=lucaApplyApi.error.empty()?lucaApply.message:lucaApplyApi.error;
        LucaPublishApply();
        return;
    }
    if(!lucaApply.captured) {
        lucaApply.message="No original Luca layout snapshot for this session";
        LucaPublishApply();
        return;
    }
    ThreadScope scope(InLuca);
    if(!scope.entered) return;
    Ptr tree{};
    if(!TryInvokeObject(lucaApplyApi.getTree,nullptr,nullptr,tree)||!tree) {
        lucaApply.message="No planet tree in the current scene; restore skipped";
        LucaPublishApply();
        return;
    }
    std::vector<uint32_t> layout;
    std::vector<LucaSlotInfo> infos;
    bool readable=LucaReadTreeState(tree,layout,infos);
    if(!readable) {
        lucaApply.message="Planet tree Luca state could not be read; restore skipped";
        LucaPublishApply();
        return;
    }
    unsigned failures{};
    unsigned changed{};
    bool unpatched=false;
    for(auto& entry:lucaApply.patchedEntries) {
        if(entry.object&&OutfitReadable(entry.object)) {
            auto* bytes=static_cast<unsigned char*>(entry.object);
            memcpy(bytes+lucaApplyApi.slotIdxOffset,&entry.originalSlot,sizeof(entry.originalSlot));
            memcpy(bytes+lucaApplyApi.idOffset,&entry.originalId,sizeof(entry.originalId));
            memcpy(bytes+lucaApplyApi.activateOffset,&entry.originalActive,sizeof(entry.originalActive));
            unpatched=true;
            changed++;
            Log("[LUCA] restore id=%u slot=%d reverted LucaDataList entry",entry.originalId,entry.originalSlot);
        }
    }
    lucaApply.patchedEntries.clear();
    size_t slots=std::max(layout.size(),lucaApply.originalLayout.size());
    for(size_t i=0;i<slots;++i) {
        uint32_t want=i<lucaApply.originalLayout.size()?lucaApply.originalLayout[i]:0;
        uint32_t have=i<layout.size()?layout[i]:0;
        if(want==have) continue;
        int32_t slotArg=static_cast<int32_t>(i);
        uint32_t idArg=want;
        Ptr args[]={&slotArg,&idArg};
        Ptr ignored{};
        ++changed;
        if(!TryInvokeObject(lucaApplyApi.applySlot,tree,args,ignored)) ++failures;
    }
    std::vector<uint32_t> afterLayout;
    std::vector<LucaSlotInfo> afterInfos;
    bool afterOk=LucaReadTreeState(tree,afterLayout,afterInfos);
    bool restored=afterOk&&afterLayout.size()>=lucaApply.originalLayout.size();
    if(restored) {
        for(size_t i=0;i<lucaApply.originalLayout.size();++i)
            if(afterLayout[i]!=lucaApply.originalLayout[i]) { restored=false; break; }
    }
    if((changed&&!restored||unpatched)&&lucaApplyApi.setLucaBall) {
        Ptr voidResult{};
        TryInvokeObject(lucaApplyApi.setLucaBall,tree,nullptr,voidResult);
        afterOk=LucaReadTreeState(tree,afterLayout,afterInfos);
        restored=afterOk&&afterLayout.size()>=lucaApply.originalLayout.size();
        if(restored) {
            for(size_t i=0;i<lucaApply.originalLayout.size();++i)
                if(afterLayout[i]!=lucaApply.originalLayout[i]) { restored=false; break; }
        }
    }
    bool wasApplied=lucaApply.applied;
    lucaApply.applied=false;
    lucaApply.appliedId=0;
    lucaApply.appliedSlot=-1;
    lucaApply.appliedIds.clear();
    lucaApply.appliedSlots.clear();
    std::string heartNote;
    try { LucaHeartRestore(heartNote); }
    catch(const std::exception& e) { heartNote=std::string("heart restore exception: ")+e.what(); }
    if(restored) lucaApply.message="Original Luca layout restored locally";
    else if(wasApplied) lucaApply.message="Restore calls sent but the planet tree did not confirm the original layout";
    else lucaApply.message="Layout already matches the original snapshot";
    if(!heartNote.empty()) lucaApply.message+=" | "+heartNote;
    if(failures) lucaApply.message+=" (some calls failed)";
    Log("[LUCA] restore failures=%u restored=%d",failures,restored?1:0);
    int32_t unlockedSlots=-1;
    if(lucaApplyApi.getUnlockedSlotNum)
        TryInvokeValue(lucaApplyApi.getUnlockedSlotNum,nullptr,nullptr,unlockedSlots);
    luca.SetApplyMany(true,lucaApply.applied,lucaApply.appliedIds,lucaApply.appliedSlots,
        lucaApply.captured,afterLayout.empty()?layout:afterLayout,unlockedSlots,lucaApply.message,GetTickCount64());
}

unsigned GuardRestoreLuca() {
    __try { RestoreLucaCore(); return 0; }
    __except(OutfitIsFatal(GetExceptionCode())?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) {
        unsigned code=GetExceptionCode();
        PublishLucaApplyFault();
        return code;
    }
}

// Periodic read-only refresh so the panel reflects the live tree without
// ever touching the server.
void TrackLucaApply() {
    if(!lucaApplyApi.initialized||!lucaApplyApi.resolved||lucaApplyApi.faulted) return;
    Ptr tree{};
    if(!TryInvokeObject(lucaApplyApi.getTree,nullptr,nullptr,tree)||!tree) {
        LucaPublishApply();
        return;
    }
    std::vector<uint32_t> layout;
    std::vector<LucaSlotInfo> infos;
    if(!LucaReadTreeState(tree,layout,infos)) { LucaPublishApply(); return; }
    if(!lucaApply.captured&&!layout.empty()) {
        lucaApply.originalLayout=layout;
        lucaApply.captured=true;
    }
    if(lucaApply.applied&&!lucaApply.appliedIds.empty()) {
        bool still=true;
        for(size_t i=0;i<lucaApply.appliedIds.size();++i) {
            int32_t slot=i<lucaApply.appliedSlots.size()?lucaApply.appliedSlots[i]:-1;
            uint32_t id=lucaApply.appliedIds[i];
            if(slot<0||(!LucaLayoutContains(layout,slot,id)&&!LucaDataContains(infos,slot,id))) { still=false; break; }
        }
        if(!still) {
            lucaApply.applied=false;
            lucaApply.message="Planet tree no longer shows the applied Luca (scene or server refresh)";
        }
    }
    int32_t unlockedSlots=-1;
    if(lucaApplyApi.getUnlockedSlotNum)
        TryInvokeValue(lucaApplyApi.getUnlockedSlotNum,nullptr,nullptr,unlockedSlots);
    luca.SetApplyMany(true,lucaApply.applied,lucaApply.appliedIds,lucaApply.appliedSlots,
        lucaApply.captured,layout,unlockedSlots,lucaApply.message,GetTickCount64());
}

unsigned GuardTrackLuca() {
    __try { TrackLucaApply(); return 0; }
    __except(OutfitIsFatal(GetExceptionCode())?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) { return GetExceptionCode(); }
}

// ---- Runtime API probe ----------------------------------------------------
// Managed names are only readable at runtime; the probe writes a plain text
// report so the Luca apply path can be bound against the real API.

void LucaAppendFormat(std::string& out,const char* format,...) {
    char buffer[2048]{};
    va_list args; va_start(args,format);
    _vsnprintf_s(buffer,sizeof(buffer),_TRUNCATE,format,args);
    va_end(args);
    out+=buffer;
}

std::string LucaTypeName(Ptr type) {
    if(!type) return "?";
    const char* name=api.typeName(type);
    return name?name:"?";
}

std::string LucaMethodSignature(Ptr method) {
    std::string line;
    uint32_t impl{};
    bool isStatic=(api.methodFlags(method,&impl)&0x10)!=0;
    line+=isStatic?"static ":"instance ";
    line+=LucaTypeName(api.returnType(method));
    line+=' ';
    line+=api.methodName(method);
    line+='(';
    uint32_t count=api.paramCount(method);
    for(uint32_t i=0;i<count&&i<16;++i) {
        if(i) line+=", ";
        line+=LucaTypeName(api.param(method,i));
        if(lucaParamName) {
            const char* paramName=lucaParamName(method,i);
            if(paramName&&*paramName) { line+=' '; line+=paramName; }
        }
    }
    line+=')';
    if(api.generic(method)) line+=" [generic]";
    return line;
}

void LucaDumpClass(std::string& out,Ptr cls,const char* imageName) {
    const char* namespaze=api.classNamespace(cls);
    const char* name=api.className(cls);
    LucaAppendFormat(out,"class %s!%s%s%s\n",imageName,namespaze&&*namespaze?namespaze:"",
        namespaze&&*namespaze?".":"",name?name:"?");
    Ptr iterator{};
    while(Ptr field=api.fields(cls,&iterator)) {
        uint32_t flags=lucaFieldFlags?lucaFieldFlags(field):0;
        std::string type=LucaTypeName(api.fieldType(field));
        LucaAppendFormat(out,"  field %s %s %s +0x%zx\n",(flags&0x10)?"static":"instance",
            type.c_str(),api.fieldName(field),api.fieldOffset(field));
    }
    iterator=nullptr;
    while(Ptr property=api.properties(cls,&iterator)) {
        Ptr getter=api.getter(property); Ptr setter=api.setter(property);
        std::string type=getter?LucaTypeName(api.returnType(getter)):"?";
        LucaAppendFormat(out,"  prop %s %s%s%s\n",type.c_str(),api.propertyName(property),
            getter?" get":"",setter?" set":"");
    }
    iterator=nullptr;
    while(Ptr method=api.methods(cls,&iterator)) {
        std::string signature=LucaMethodSignature(method);
        uint32_t token=api.methodToken?api.methodToken(method):0;
        if(token) LucaAppendFormat(out,"  method token=0x%08x %s\n",token,signature.c_str());
        else LucaAppendFormat(out,"  method %s\n",signature.c_str());
    }
    out+='\n';
}

// Appends "name = value" for every readable scalar/String property of a row.
void LucaDumpInstance(std::string& out,Ptr instance,Ptr cls,const char* indent,unsigned maxMembers) {
    std::string line(indent);
    unsigned count=0;
    Ptr iterator{};
    while(Ptr property=api.properties(cls,&iterator)) {
        if(count>=maxMembers) break;
        Ptr getter=api.getter(property);
        if(!getter||api.paramCount(getter)||api.generic(getter)) continue;
        const char* propertyName=api.propertyName(property);
        if(!propertyName) continue;
        const char* typeName=api.typeName(api.returnType(getter));
        if(!typeName) continue;
        std::string value;
        if(!strcmp(typeName,"System.String")) {
            Ptr text{};
            if(TryInvokeObject(getter,instance,nullptr,text)) {
                std::string s=LucaString(text);
                for(char& c:s) if(c=='\n'||c=='\r') c=' ';
                value="\""+s+"\"";
            } else continue;
        } else if(!strcmp(typeName,"System.UInt32")) {
            uint32_t v{}; if(!TryInvokeValue(getter,instance,nullptr,v)) continue;
            value=std::to_string(v);
        } else if(!strcmp(typeName,"System.Int32")) {
            int32_t v{}; if(!TryInvokeValue(getter,instance,nullptr,v)) continue;
            value=std::to_string(v);
        } else if(!strcmp(typeName,"System.UInt64")||!strcmp(typeName,"System.Int64")) {
            int64_t v{}; if(!TryInvokeValue(getter,instance,nullptr,v)) continue;
            value=std::to_string(v);
        } else if(!strcmp(typeName,"System.Single")) {
            float v{}; if(!TryInvokeValue(getter,instance,nullptr,v)) continue;
            char number[48]{}; sprintf_s(number,"%.4f",v); value=number;
        } else if(!strcmp(typeName,"System.Boolean")) {
            bool v{}; if(!TryInvokeValue(getter,instance,nullptr,v)) continue;
            value=v?"true":"false";
        } else {
            continue;
        }
        if(line.size()>strlen(indent)) line+="; ";
        line+=propertyName; line+="="; line+=value;
        ++count;
    }
    if(count) { out+=line; out+='\n'; }
}

void LucaDumpExcelTable(std::string& out,Ptr common,Ptr property) {
    Ptr getter=api.getter(property);
    if(!getter) return;
    std::string tableName(api.propertyName(property)?api.propertyName(property):"?");
    std::string typeName=LucaTypeName(api.returnType(getter));
    Ptr table{};
    std::string reason;
    std::string typeReason;
    Ptr tableClass=nullptr;
    try { tableClass=LucaClass(common,LucaShortName(typeName.c_str()),"Rows"); }
    catch(const std::exception&) { tableClass=nullptr; }
    if(!LucaTableFromDatabaseDiag(getter,table,reason)) {
        if(tableClass&&AcquireLucaTableViaTypeClass(tableClass,table)) {
            LucaAppendFormat(out,"\n[table %s] database path failed (%s); loaded via GetTable(Type)\n",
                tableName.c_str(),reason.c_str());
        } else {
            if(!lucaApi.typeTableResolved) typeReason="GetTable(Type) unresolved";
            else if(!tableClass) typeReason="table class missing";
            else typeReason="GetTable(Type) returned null";
            LucaAppendFormat(out,"\n[table %s] not available (database: %s; %s)\n",
                tableName.c_str(),reason.c_str(),typeReason.c_str());
            return;
        }
    }
    if(!tableClass) {
        try {
            tableClass=LucaClass(common,LucaShortName(typeName.c_str()),"Rows");
        } catch(const std::exception& e) {
            LucaAppendFormat(out,"\n[table %s] class lookup failed: %s\n",tableName.c_str(),e.what());
            return;
        }
    }
    Ptr rowsLength=nullptr, rows=nullptr;
    try { rowsLength=Property(tableClass,"RowsLength"); } catch(const std::exception&) {}
    Ptr iterator{};
    while(Ptr method=api.methods(tableClass,&iterator)) {
        if(strcmp(api.methodName(method),"Rows")) continue;
        if(api.paramCount(method)!=1||api.generic(method)) continue;
        if(strcmp(api.typeName(api.param(method,0)),"System.Int32")) continue;
        rows=method; break;
    }
    if(!rowsLength||!rows) {
        LucaAppendFormat(out,"\n[table %s] Rows accessors missing\n",tableName.c_str());
        return;
    }
    int length{};
    if(!TryInvokeValue(rowsLength,table,nullptr,length)||length<0) {
        LucaAppendFormat(out,"\n[table %s] RowsLength failed\n",tableName.c_str());
        return;
    }
    std::string rowType=LucaTypeName(api.returnType(rows));
    Ptr rowClass=nullptr;
    try { rowClass=LucaClass(common,LucaShortName(rowType.c_str()),"GetMainKey"); }
    catch(const std::exception& e) {
        LucaAppendFormat(out,"\n[table %s] row class lookup failed: %s\n",tableName.c_str(),e.what());
        return;
    }
    unsigned limit=static_cast<unsigned>(std::min(length,600));
    LucaAppendFormat(out,"\n[table %s] rows=%d showing=%u\n",tableName.c_str(),length,limit);
    for(unsigned i=0;i<limit;++i) {
        int32_t index=static_cast<int32_t>(i);
        Ptr args[]={&index};
        Ptr boxed{};
        if(!TryInvokeObject(rows,table,args,boxed)||!boxed) continue;
        Ptr row=api.unbox(boxed);
        if(!row) continue;
        std::string line;
        LucaDumpInstance(line,row,rowClass,"    ",24);
        if(!line.empty()) {
            out+=line;
            if(lucaApi.localizeName) {
                // Cross-check the localized name against the raw row fields.
                Ptr idGetter=nullptr;
                try { idGetter=Property(rowClass,"lucaid"); }
                catch(const std::exception&) {}
                uint32_t lucaId{};
                if(idGetter&&TryInvokeValue(idGetter,row,nullptr,lucaId)&&lucaId) {
                    Ptr idArgs[]={&lucaId};
                    Ptr text{};
                    if(TryInvokeObject(lucaApi.localizeName,nullptr,idArgs,text)) {
                        std::string localized=LucaString(text);
                        for(char& c:localized) if(c=='\n'||c=='\r') c=' ';
                        if(!localized.empty()) {
                            out+="      localized=\""; out+=localized; out+="\"\n";
                        }
                    }
                }
            }
        }
    }
}

void LucaProbeWriteFile(const std::wstring& path,const std::string& data,std::string& error) {
    HANDLE file=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) { error="Cannot create probe file"; return; }
    const char* cursor=data.data(); size_t remaining=data.size();
    while(remaining) {
        DWORD chunk=static_cast<DWORD>(std::min<size_t>(remaining,1u<<20));
        DWORD written{};
        if(!WriteFile(file,cursor,chunk,&written,nullptr)||!written) {
            CloseHandle(file); error="Cannot write probe file"; return;
        }
        cursor+=written; remaining-=written;
    }
    CloseHandle(file);
}

// Read-only native diagnostics for the scene effect controller: which scene
// type the game reports, whether the effect-update gate passes, and which
// Luca id list the controller actually sees. Addresses come from the fixed
// RVA profile only (same SHA-256 gate as every other game call).
struct LucaSceneDiag {
    bool ran{};
    unsigned long long exception{};
    uint32_t sceneType{};
    uint64_t acc{};
    bool gate{};
    Ptr idList{};
    Ptr envMgr{}, envMgr10{}, envMgrF8{};
    int32_t envMgr84{-1};
};

void LucaReadSceneDiag(LucaSceneDiag& d) {
    if(!table.ready) return;
    auto sceneTypeFn=reinterpret_cast<uint32_t(*)()>(table.method(0x601df44));
    auto accFn=reinterpret_cast<uint64_t(*)(int)>(table.method(0x601df0c));
    auto gateFn=reinterpret_cast<bool(*)(uint64_t)>(table.method(0x601d784));
    auto idListFn=reinterpret_cast<Ptr(*)(uint64_t)>(table.method(0x601d787));
    if(Executable(reinterpret_cast<Ptr>(sceneTypeFn))) d.sceneType=sceneTypeFn();
    if(Executable(reinterpret_cast<Ptr>(accFn))) d.acc=accFn(0);
    if(Executable(reinterpret_cast<Ptr>(gateFn))) d.gate=gateFn(d.acc);
    if(Executable(reinterpret_cast<Ptr>(idListFn))) d.idList=idListFn(d.acc);
    Ptr envSlot{};
    memcpy(&envSlot,reinterpret_cast<unsigned char*>(table.base)+0x5312328,sizeof(envSlot));
    if(envSlot&&OutfitReadable(envSlot)) {
        d.envMgr=envSlot;
        memcpy(&d.envMgr10,static_cast<unsigned char*>(envSlot)+0x10,sizeof(Ptr));
        memcpy(&d.envMgr84,static_cast<unsigned char*>(envSlot)+0x84,sizeof(int32_t));
        memcpy(&d.envMgrF8,static_cast<unsigned char*>(envSlot)+0xf8,sizeof(Ptr));
    }
    d.ran=true;
}

unsigned GuardLucaSceneDiag(LucaSceneDiag& d) {
    __try { LucaReadSceneDiag(d); return 0; }
    __except(OutfitIsFatal(GetExceptionCode())?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) {
        d.exception=GetExceptionCode();
        return static_cast<unsigned>(d.exception);
    }
}

void RunLucaProbe() {
    std::wstring directory;
    wchar_t local[32768]{};
    DWORD length=GetEnvironmentVariableW(L"LOCALAPPDATA",local,static_cast<DWORD>(std::size(local)));
    if(!length||length>=std::size(local)) {
        luca.SetProbe(false,false,true,0,0,{},"LOCALAPPDATA unavailable");
        return;
    }
    directory=std::wstring(local)+L"\\PetitPlanetGM";
    CreateDirectoryW(directory.c_str(),nullptr);
    std::wstring path=directory+L"\\luca-probe.txt";
    std::string displayPath;
    {
        int chars=WideCharToMultiByte(CP_UTF8,0,path.c_str(),int(path.size()),nullptr,0,nullptr,nullptr);
        if(chars>0) {
            displayPath.resize(static_cast<size_t>(chars));
            WideCharToMultiByte(CP_UTF8,0,path.c_str(),int(path.size()),displayPath.data(),chars,nullptr,nullptr);
        }
    }
    luca.SetProbe(true,false,false,0,0,displayPath,"Scanning runtime metadata...");
    std::string report;
    report.reserve(1<<16);
    report+="# PetitPlanet GM - Luca API probe\n";
    uint32_t classCount=0, memberCount=0;
    constexpr size_t ReportLimit=16u<<20;
    try {
        EnsureOutfitFieldApis();
        EnsureLucaProbeApis();
        if(!lucaApi.initialized) InitLucaCatalog();
        LucaEnsureLoaded();
        Ptr domain=api.domain();
        size_t imageCount{};
        Ptr* images=api.assemblies(domain,&imageCount);
        if(!images) throw std::runtime_error("No assemblies");
        // 1. Full dump for classes whose name or namespace matches Luca tokens.
        //    Scan every assembly: the script metadata names live in several images.
        report+="\n[Section: Luca classes]\n";
        for(size_t i=0;i<imageCount&&report.size()<ReportLimit;++i) {
            Ptr image=api.image(images[i]);
            if(!image) continue;
            const char* imageName=api.imageName(image);
            if(!imageName) imageName="?";
            size_t count=api.classCount(image);
            for(size_t c=0;c<count&&report.size()<ReportLimit;++c) {
                Ptr cls=api.classAt(image,c);
                const char* name=api.className(cls);
                const char* namespaze=api.classNamespace(cls);
                if(!LucaHasToken(name)&&!LucaHasToken(namespaze)) continue;
                LucaDumpClass(report,cls,imageName);
                ++classCount;
            }
        }
        // 2. Member-level matches on every class (catches obfuscated class names
        //    that still carry readable member names).
        report+="\n[Section: member matches]\n";
        for(size_t i=0;i<imageCount&&memberCount<40000&&report.size()<ReportLimit;++i) {
            Ptr image=api.image(images[i]);
            if(!image) continue;
            const char* imageName=api.imageName(image);
            if(!imageName) imageName="?";
            size_t count=api.classCount(image);
            for(size_t c=0;c<count&&memberCount<40000&&report.size()<ReportLimit;++c) {
                Ptr cls=api.classAt(image,c);
                const char* name=api.className(cls);
                const char* namespaze=api.classNamespace(cls);
                if(LucaHasToken(name)||LucaHasToken(namespaze)) continue; // already dumped
                bool header=false;
                auto ensureHeader=[&]() {
                    if(header) return;
                    header=true;
                    LucaAppendFormat(report,"%s!%s%s%s\n",imageName,
                        namespaze&&*namespaze?namespaze:"",namespaze&&*namespaze?".":"",name?name:"?");
                };
                Ptr iterator{};
                while(Ptr field=api.fields(cls,&iterator)) {
                    if(!LucaHasToken(api.fieldName(field))) continue;
                    ensureHeader();
                    uint32_t flags=lucaFieldFlags?lucaFieldFlags(field):0;
                    std::string type=LucaTypeName(api.fieldType(field));
                    LucaAppendFormat(report,"  field %s %s %s +0x%zx\n",(flags&0x10)?"static":"instance",
                        type.c_str(),api.fieldName(field),api.fieldOffset(field));
                    ++memberCount;
                }
                iterator=nullptr;
                while(Ptr property=api.properties(cls,&iterator)) {
                    if(!LucaHasToken(api.propertyName(property))) continue;
                    ensureHeader();
                    Ptr getter=api.getter(property);
                    std::string type=getter?LucaTypeName(api.returnType(getter)):"?";
                    LucaAppendFormat(report,"  prop %s %s\n",type.c_str(),api.propertyName(property));
                    ++memberCount;
                }
                iterator=nullptr;
                while(Ptr method=api.methods(cls,&iterator)) {
                    if(!LucaHasToken(api.methodName(method))) continue;
                    ensureHeader();
                    std::string signature=LucaMethodSignature(method);
                    uint32_t token=api.methodToken?api.methodToken(method):0;
                    if(token) LucaAppendFormat(report,"  method token=0x%08x %s\n",token,signature.c_str());
                    else LucaAppendFormat(report,"  method %s\n",signature.c_str());
                    ++memberCount;
                }
            }
        }
        // 3. Excel table getters and their actual rows (including names).
        report+="\n[Section: Luca config tables]\n";
        try {
            Ptr common=FindImage("Assembly-Common.dll");
            if(common&&lucaApi.excelDatabase) {
                Ptr iterator{};
                while(Ptr property=api.properties(lucaApi.excelDatabase,&iterator)) {
                    Ptr getter=api.getter(property);
                    if(!getter||api.generic(getter)) continue;
                    const char* propType=api.typeName(api.returnType(getter));
                    const char* propName=api.propertyName(property);
                    if(!LucaHasToken(propType)&&!LucaHasToken(propName)) continue;
                    LucaAppendFormat(report,"\n  prop %s : %s\n",propName?propName:"?",propType?propType:"?");
                    ++memberCount;
                    if(lucaApi.databaseLayoutResolved)
                        LucaDumpExcelTable(report,common,property);
                }
            }
        } catch(const std::exception& e) {
            LucaAppendFormat(report,"  ExcelDatabase scan failed: %s\n",e.what());
        }
        // 4. Current planet tree Luca state (apply diagnostics).
        report+="\n[Section: Luca apply state]\n";
        try {
            if(EnsureLucaApply()) {
                Ptr tree{};
                if(TryInvokeObject(lucaApplyApi.getTree,nullptr,nullptr,tree)&&tree) {
                    std::vector<uint32_t> layout;
                    std::vector<LucaSlotInfo> infos;
                    if(LucaReadTreeState(tree,layout,infos)) {
                        LucaAppendFormat(report,"  tree=%p layout=%zu dataListOffset=0x%zx\n",
                            tree,layout.size(),lucaApplyApi.treeDataListOffset);
                        for(size_t i=0;i<layout.size();++i)
                            LucaAppendFormat(report,"  slot %zu id=%u\n",i,layout[i]);
                        for(const auto& info:infos)
                            LucaAppendFormat(report,"  data slot=%d id=%u active=%d\n",
                                info.slot,info.id,info.active?1:0);
                    } else {
                        report+="  tree present but Luca state unreadable\n";
                    }
                    int32_t unlocked=0;
                    if(lucaApplyApi.getUnlockedSlotNum&&TryInvokeValue(lucaApplyApi.getUnlockedSlotNum,nullptr,nullptr,unlocked))
                        LucaAppendFormat(report,"  unlockedSlots=%d\n",unlocked);
                    for(size_t i=0;i<layout.size()&&i<16&&lucaApplyApi.isSlotUnlocked;++i) {
                        uint32_t slotValue=static_cast<uint32_t>(i);
                        Ptr args[]={&slotValue};
                        bool open{};
                        if(TryInvokeValue(lucaApplyApi.isSlotUnlocked,nullptr,args,open))
                            LucaAppendFormat(report,"  slot %zu unlocked=%d\n",i,open?1:0);
                    }
                    auto readListCount=[&](size_t offset,const char* label) {
                        if(!offset) return;
                        Ptr list{};
                        memcpy(&list,static_cast<unsigned char*>(tree)+offset,sizeof(list));
                        int32_t size=-1;
                        if(list&&OutfitReadable(list))
                            memcpy(&size,static_cast<unsigned char*>(list)+OutfitListSizeOffset,sizeof(size));
                        LucaAppendFormat(report,"  %s=%p size=%d\n",label,list,size);
                    };
                    readListCount(lucaApplyApi.tempGoOffset,"_tempGo");
                    readListCount(lucaApplyApi.onBranchOffset,"_lucaOnBranch");
                    readListCount(lucaApplyApi.tempSwapTargetOffset,"_lucaTempSwapTarget");
                    readListCount(lucaApplyApi.tempSwapSnapshotOffset,"_lucaTempSwapSnapshot");
                    Ptr dataList{};
                    if(lucaApplyApi.treeDataListOffset)
                        memcpy(&dataList,static_cast<unsigned char*>(tree)+lucaApplyApi.treeDataListOffset,sizeof(dataList));
                    LucaAppendFormat(report,"  dataListField=%p\n",dataList);
                } else {
                    report+="  no planet tree in current scene\n";
                }
                // Read-only look at LucaHeartData (equipped ids + heart entries +
                // effect table) via the Lua bridge helper.
                try {
                    Ptr game=FindImage("Assembly-CSharp.dll");
                    Ptr util=game?OutfitClass(game,"CsLucaHeartModuleUtil","get_LucaHeartData"):nullptr;
                    Ptr getHeart=util?Method(util,"get_LucaHeartData","miHoYo.HYG.LucaHeartData",{}):nullptr;
                    Ptr heart{};
                    if(getHeart&&TryInvokeObject(getHeart,nullptr,nullptr,heart)&&heart) {
                        LucaAppendFormat(report,"  LucaHeartData=%p\n",heart);
                        Ptr cls=api.objectClass(heart);
                        Ptr equipped=cls?Method(cls,"GetEquippedLucaIds",
                            "System.Collections.Generic.List<System.UInt32>",{}):nullptr;
                        Ptr list{};
                        if(equipped&&TryInvokeObject(equipped,heart,nullptr,list)&&list) {
                            std::vector<uint32_t> ids;
                            if(LucaReadUIntList(list,ids,64))
                                LucaAppendFormat(report,"  equippedIds=[%s]\n",LucaJoinIds(ids).c_str());
                        }
                        Ptr execute{};
                        if(lucaApplyApi.heartExecuteOffset)
                            memcpy(&execute,static_cast<unsigned char*>(heart)+lucaApplyApi.heartExecuteOffset,sizeof(execute));
                        LucaAppendFormat(report,"  heartDatasOffset=0x%zx effectExecute=%p effectsDictOffset=0x%zx\n",
                            lucaApplyApi.heartDatasOffset,execute,lucaApplyApi.heartEffectsDictOffset);
                        if(lucaApplyApi.heartActivatedOffset) {
                            Ptr activatedList=LucaHeartActivatedList(heart);
                            std::vector<uint32_t> activatedIds;
                            bool activatedOk=LucaHeartReadActivated(heart,activatedIds);
                            LucaAppendFormat(report,"  ActivatedLucaHeartList offset=0x%zx list=%p ok=%d ids=[%s] clear=%p add=%p\n",
                                lucaApplyApi.heartActivatedOffset,activatedList,activatedOk?1:0,
                                LucaJoinIds(activatedIds).c_str(),lucaApplyApi.heartListClear,lucaApplyApi.heartListAdd);
                        } else {
                            report+="  ActivatedLucaHeartList not bound\n";
                        }
                        std::vector<LucaHeartEntry> entries;
                        bool entriesOk=lucaApplyApi.singleClass&&LucaReadHeartDataList(heart,entries,256);
                        LucaAppendFormat(report,"  heartDatas count=%zu ok=%d\n",entries.size(),entriesOk?1:0);
                        for(const auto& entry:entries) {
                            Ptr cfgList{};
                            int32_t cfgCount=-1;
                            if(entry.object&&lucaApplyApi.singleEffectCfgsOffset) {
                                memcpy(&cfgList,static_cast<unsigned char*>(entry.object)+lucaApplyApi.singleEffectCfgsOffset,sizeof(cfgList));
                                if(cfgList&&OutfitReadable(cfgList))
                                    memcpy(&cfgCount,static_cast<unsigned char*>(cfgList)+OutfitListSizeOffset,sizeof(cfgCount));
                            }
                            unsigned char cfgBytes[16]{};
                            if(entry.object&&lucaApplyApi.singleCfgOffset&&OutfitReadable(entry.object))
                                memcpy(cfgBytes,static_cast<unsigned char*>(entry.object)+lucaApplyApi.singleCfgOffset,16);
                            std::string cfgHex;
                            for(unsigned char c:cfgBytes) {
                                char buf[4]; snprintf(buf,sizeof(buf),"%02x",c); cfgHex+=buf;
                            }
                            LucaAppendFormat(report,"  heart id=%u slot=%u eq=%d unlock=%d pt=%d cfg=[%s] effectCfgs=%d\n",
                                entry.id,entry.slot,entry.equipped?1:0,entry.unlocked?1:0,entry.isPtPlayed?1:0,
                                cfgHex.c_str(),cfgCount);
                        }
                        // FindLucaHeartDataById(201018)
                        if(lucaApplyApi.heartFind) {
                            uint32_t probeId=201018;
                            Ptr args[]={&probeId};
                            Ptr found{};
                            bool ok=TryInvokeObject(lucaApplyApi.heartFind,heart,args,found);
                            LucaAppendFormat(report,"  FindLucaHeartDataById(201018) ok=%d ptr=%p\n",ok?1:0,found);
                        }
                        // GetEquipedLucaByEffectId for effect ids 1..13
                        if(lucaApplyApi.heartByEffect) {
                            for(uint32_t effectId=1;effectId<=13;++effectId) {
                                std::vector<uint32_t> ids;
                                if(LucaHeartReadByEffect(heart,effectId,ids))
                                    LucaAppendFormat(report,"  effect %u equipped=[%s]\n",effectId,LucaJoinIds(ids).c_str());
                            }
                        }
                        // _effectsDict keys/values (Dictionary<Int32, List<...>>)
                        if(execute&&OutfitReadable(execute)&&lucaApplyApi.heartEffectsDictOffset) {
                            Ptr dict{};
                            memcpy(&dict,static_cast<unsigned char*>(execute)+lucaApplyApi.heartEffectsDictOffset,sizeof(dict));
                            LucaAppendFormat(report,"  effectsDict=%p\n",dict);
                            if(dict&&OutfitReadable(dict)) {
                                Ptr dictClass=api.objectClass(dict);
                                size_t entriesOffset=0, countOffset=0;
                                Ptr iterator{};
                                while(Ptr field=api.fields(dictClass,&iterator)) {
                                    const char* name=api.fieldName(field);
                                    if(!strcmp(name,"_entries")) entriesOffset=api.fieldOffset(field);
                                    else if(!strcmp(name,"_count")) countOffset=api.fieldOffset(field);
                                }
                                Ptr dictEntries{};
                                int32_t dictCount=-1;
                                if(entriesOffset)
                                    memcpy(&dictEntries,static_cast<unsigned char*>(dict)+entriesOffset,sizeof(dictEntries));
                                if(countOffset)
                                    memcpy(&dictCount,static_cast<unsigned char*>(dict)+countOffset,sizeof(dictCount));
                                LucaAppendFormat(report,"  effectsDict entriesOffset=0x%zx countOffset=0x%zx entries=%p count=%d\n",
                                    entriesOffset,countOffset,dictEntries,dictCount);
                                if(dictEntries&&OutfitReadable(dictEntries)&&dictCount>=0&&dictCount<64) {
                                    int64_t arrLen{};
                                    memcpy(&arrLen,static_cast<unsigned char*>(dictEntries)+OutfitArrayLengthOffset,sizeof(arrLen));
                                    std::string keys;
                                    for(int32_t i=0;i<dictCount;++i) {
                                        // Dictionary Entry<int, object>: hashCode +0, next +4, key +8, value +16 (24 bytes)
                                        int32_t key{};
                                        Ptr value{};
                                        auto* base=static_cast<unsigned char*>(dictEntries)+OutfitArrayDataOffset+static_cast<size_t>(i)*24;
                                        memcpy(&key,base+8,sizeof(key));
                                        memcpy(&value,base+16,sizeof(value));
                                        int32_t valueSize=-1;
                                        if(value&&OutfitReadable(value))
                                            memcpy(&valueSize,static_cast<unsigned char*>(value)+OutfitListSizeOffset,sizeof(valueSize));
                                        if(i) keys+=", ";
                                        keys+=std::to_string(key);
                                        if(valueSize>=0) keys+="("+std::to_string(valueSize)+")";
                                    }
                                    LucaAppendFormat(report,"  effectsDict keys=[%s] (arrayLen=%lld)\n",
                                        keys.c_str(),static_cast<long long>(arrLen));
                                }
                            }
                        }
                    } else {
                        report+="  LucaHeartData unavailable\n";
                    }
                } catch(const std::exception& e) {
                    LucaAppendFormat(report,"  LucaHeartData scan failed: %s\n",e.what());
                }
                // Scene-side effect controller diagnostics (read-only, fixed RVAs).
                try {
                    LucaSceneDiag diag{};
                    GuardLucaSceneDiag(diag);
                    Ptr accPtr=reinterpret_cast<Ptr>(diag.acc);
                    LucaAppendFormat(report,"  sceneDiag ran=%d exception=0x%llx tableReady=%d sceneType=%u acc=%p gate=%d idList=%p\n",
                        diag.ran?1:0,diag.exception,table.ready?1:0,diag.sceneType,accPtr,diag.gate?1:0,diag.idList);
                    if(diag.idList&&OutfitReadable(diag.idList)) {
                        std::vector<uint32_t> ids;
                        bool ok=LucaReadUIntList(diag.idList,ids,64);
                        const char* name="?";
                        const char* namespaze="?";
                        if(ok) {
                            Ptr cls=api.objectClass(diag.idList);
                            if(cls&&api.className(cls)) name=api.className(cls);
                            if(cls&&api.classNamespace(cls)) namespaze=api.classNamespace(cls);
                        }
                        LucaAppendFormat(report,"  sceneDiag idList type=%s.%s ok=%d ids=[%s]\n",
                            namespaze,name,ok?1:0,LucaJoinIds(ids).c_str());
                    }
                    LucaAppendFormat(report,"  sceneDiag envMgr=%p envMgr+0x10=%p envMgr+0x84=%d envMgr+0xf8=%p\n",
                        diag.envMgr,diag.envMgr10,diag.envMgr84,diag.envMgrF8);
                } catch(const std::exception& e) {
                    LucaAppendFormat(report,"  sceneDiag failed: %s\n",e.what());
                }
            } else {
                LucaAppendFormat(report,"  apply bindings unavailable: %s\n",lucaApplyApi.error.c_str());
            }
        } catch(const std::exception& e) {
            LucaAppendFormat(report,"  apply state failed: %s\n",e.what());
        }
        LucaAppendFormat(report,"\n# classes=%u members=%u\n",classCount,memberCount);
    } catch(const std::exception& e) {
        luca.SetProbe(false,false,true,classCount,memberCount,displayPath,e.what());
        return;
    }
    std::string writeError;
    LucaProbeWriteFile(path,report,writeError);
    if(!writeError.empty()) {
        luca.SetProbe(false,false,true,classCount,memberCount,displayPath,writeError);
        return;
    }
    luca.SetProbe(false,true,false,classCount,memberCount,displayPath,"Probe written");
}

unsigned GuardLucaProbe() {
    __try { RunLucaProbe(); return 0; }
    __except(OutfitIsFatal(GetExceptionCode())?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH) { return GetExceptionCode(); }
}
