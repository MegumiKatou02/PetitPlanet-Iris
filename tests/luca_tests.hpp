#pragma once
inline void TestLuca() {
    using namespace gm;
    require(!ValidLucaId(0)&&ValidLucaId(1)&&ValidLucaId(0xFFFFFFFFu),"luca id rejects zero and accepts UInt32 values");
    uint32_t id{};
    require(ParseLucaId("1",id)&&id==1,"luca id parses one");
    require(ParseLucaId("4294967295",id)&&id==0xFFFFFFFFu,"luca id parses UInt32 maximum");
    for(const char* bad:{"","0","000","4294967296","-1","12a","12345678901"," 12"})
        require(!ParseLucaId(bad,id),"luca id rejects invalid or out-of-range input");
    require(LucaIdText("")&&LucaIdText("000123")&&LucaIdText("4294967295"),
        "luca draft accepts empty and up to ten digits");
    require(!LucaIdText("12345678901")&&!LucaIdText("12 3")&&!LucaIdText("-1"),
        "luca draft rejects overlong or non-digit text");
    LucaEntry spring{2001,"雪泉温泉水"};
    require(LucaMatches(spring,"")&&LucaMatches(spring,"温泉水")&&LucaMatches(spring,"2001"),
        "luca search matches empty query, name substring and id digits");
    require(!LucaMatches(spring,"999")&&!LucaMatches(spring,"峡谷"),"luca search rejects unrelated text");
    LucaEntry english{2002,"Snow Spring"};
    require(LucaMatches(english,"snow")&&LucaMatches(english,"SPRING"),
        "luca search folds ASCII case for names");
    require(LucaLabel(spring)=="雪泉温泉水 (2001)"&&LucaLabel(LucaEntry{})=="ID 0",
        "luca labels always include the numeric id");
    SharedLuca shared;
    auto status=shared.Status();
    require(!status.initialized&&!status.catalogAvailable&&!status.probeDone,
        "shared luca state starts uninitialized and unavailable");
    shared.MarkInitialized();
    shared.SetCatalog(true,true,false,5,10,"",42);
    status=shared.Status();
    require(status.initialized&&status.catalogAvailable&&status.catalogLoading&&
        status.catalogLoaded==5&&status.catalogTotal==10&&status.observed==42,
        "shared luca catalog progress is published as native copies");
    uint64_t version{}; std::vector<LucaEntry> catalog;
    require(!shared.CopyCatalog(version,catalog),"unpublished luca catalog stays empty");
    shared.PublishCatalog({spring,english},43);
    require(shared.CopyCatalog(version,catalog)&&catalog.size()==2&&catalog[0].id==2001,
        "published luca catalog is copied once per version");
    require(!shared.CopyCatalog(version,catalog),"unchanged luca catalog avoids repeated copies");
    status=shared.Status();
    require(status.catalogReady&&!status.catalogLoading&&status.catalogTotal==2&&status.observed==43,
        "published luca catalog marks loading complete");
    SharedLuca requested;
    require(!requested.TakeCatalogRequest()&&!requested.TakeProbeRequest(),
        "luca catalog and probe are never read without a manual request");
    requested.RequestCatalog(); requested.RequestProbe();
    require(requested.TakeCatalogRequest()&&requested.TakeProbeRequest(),
        "manual luca requests are delivered once");
    require(!requested.TakeCatalogRequest()&&!requested.TakeProbeRequest(),
        "manual luca requests are consumed exactly once");
    requested.RequestNameLookup(77);
    uint32_t lookup{};
    require(requested.TakeNameLookup(lookup)&&lookup==77,"luca name lookup request carries the id once");
    require(!requested.TakeNameLookup(lookup),"luca name lookup request is consumed once");
    requested.SetNameLookup(77,"雪泉温泉水",true);
    status=requested.Status();
    require(status.nameFound&&status.lookedUpId==77&&status.lookedUpName=="雪泉温泉水",
        "luca name lookup result is published");
    requested.SetProbe(true,false,false,0,0,"path","scanning");
    status=requested.Status();
    require(status.probeRunning&&!status.probeDone&&!status.probeFailed&&status.probeFile=="path",
        "luca probe running state is published");
    requested.SetProbe(false,true,false,12,34,"path","written");
    status=requested.Status();
    require(!status.probeRunning&&status.probeDone&&!status.probeFailed&&
        status.probeClasses==12&&status.probeMembers==34,"luca probe completion is published");
    SharedLuca apply;
    apply.SetApply(true,true,201018,1,true,{0,201018},"Local Luca applied",99);
    status=apply.Status();
    require(status.applyAvailable&&status.applied&&status.appliedId==201018&&
        status.appliedSlot==1&&status.originalCaptured&&status.slots.size()==2&&
        status.slots[1]==201018&&status.applyMessage=="Local Luca applied"&&status.observed==99,
        "luca apply result is published as native copies");
    require(!status.applyFaulted,"luca apply is not faulted after a published result");
    apply.MarkApplyFaulted("fault",100);
    status=apply.Status();
    require(status.applyFaulted&&!status.applyAvailable&&!status.applied&&
        status.appliedId==0&&status.appliedSlot==-1&&status.applyMessage=="fault"&&status.observed==100,
        "luca apply fault clears applied state and reports it");
}
