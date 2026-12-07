#!/usr/bin/env python3
"""Reject wrong baseline or unrelated changes before spending Android build resources."""
import subprocess
from pathlib import Path
BASE="baa5b453e12b097233aa9fbaa8b6a203ec1fe50c"
def git(*a):return subprocess.check_output(["git",*a],text=True).strip()
def need(x,msg):
    if not x:raise RuntimeError(msg)
need(git("merge-base",BASE,"HEAD")==BASE,"not descended from approved Release 12 commit")
allowed={
"build_android_qml.sh","src/gui/qt6-qml/CMakeLists.txt",
"src/gui/qt6-qml/components/KibitzerPanel.qml","src/gui/qt6-qml/cpp/gamehandler.cpp",
"src/gui/qt6-qml/cpp/kibitzer_progress.cpp","src/gui/qt6-qml/qml.qrc",
"scripts/build_live_historical_observations.py","scripts/audit_historical_integration_baseline.py",
"scripts/verify_live_historical_apk.py",
"docs/historical-reference-corrective.md",
"src/gui/qt6-qml/cpp/historical_live.cpp","src/gui/qt6-qml/cpp/historical_live.h",
"src/gui/qt6-qml/cpp/gamehandler.h"}
changed=git("diff","--name-only",BASE,"HEAD").splitlines()
need(all(p in allowed or p.startswith(("src/gui/qt6-qml/cpp/historical/","tests/kibitzer/historical_live/")) for p in changed),"unapproved baseline changes: "+str(changed))
def read(p):return Path(p).read_text()
def base(p):return subprocess.check_output(["git","show",BASE+":"+p],text=True)
def segment(s,a,b):
    start=s.index(a);end=s.index(b,start+len(a));return s[start:end]
page="src/gui/qt6-qml/pages/GamePage.qml"
header="src/gui/qt6-qml/cpp/gamehandler.h"
cpp="src/gui/qt6-qml/cpp/gamehandler.cpp"
qml="src/gui/qt6-qml/components/KibitzerPanel.qml"
need(read(page)==base(page) and 'autoTrialEnabled ? "STOP" : "AUTO"' in read(page),"AUTO/STOP regression")
# Exact allowed additions only: the new user preference and query API.
header_additions=[
    '\tQ_PROPERTY(int kibitzerHistoryPreference READ kibitzerHistoryPreference NOTIFY kibitzerHistoryPreferenceChanged)',
    '\tint kibitzerHistoryPreference() const { return m_kibitzerHistoryPreference; }',
    '\tQ_INVOKABLE bool kibitzerSetHistoryPreference(int requested);',
    '\tQ_INVOKABLE QVariantMap kibitzerRequestHistoricalReference(const QString &context) const;',
    '\tvoid kibitzerHistoryPreferenceChanged();',
    '\tint m_kibitzerHistoryPreference = 0; // 0 undecided, 1 retain, 2 disabled',
]
header_text=read(header)
for line in header_additions:
    need(header_text.count(line+"\n")==1,"missing/duplicate history API: "+line)
    header_text=header_text.replace(line+"\n","",1)
need(header_text==base(header) and "kibitzerAutoplayStep()" in read(header),"unapproved header or autoplay API regression")
need(segment(read(cpp),"QVariantMap GameHandler::kibitzerAutoplayStep()","QString GameHandler::kibitzerLiveContext()")==
     segment(base(cpp),"QVariantMap GameHandler::kibitzerAutoplayStep()","QString GameHandler::kibitzerLiveContext()"),"autoplay implementation changed")
need(segment(read(qml),"    function sameContext(","    // Existing GUI event coalescing interval")==
     segment(base(qml),"    function sameContext(","    // Existing GUI event coalescing interval"),"stale-context guard changed")
for p in (qml,cpp,"src/gui/qt6-qml/cpp/kibitzer_progress.cpp","src/gui/qt6-qml/qml.qrc"):
    s=read(p)
    for old in ("VerifiedPokerCatalog","verified_wsop23_nlhe.json","historicalPilot","88 actual","88 decisions",
                "PILOT CORPUS","RECORDED CASH-GAME STUDY","kibitzerRecordedCashCase","wsop2023-43-day5-nlhe"):
        need(old not in s,p+": old runtime pilot/fixture "+old)
need("historicalLiveObservations(input)" in read(cpp) and "input.actions=journal.actions()" in read(cpp),"live journal not wired")
# Explicitly approved change: no historical query in advice or AUTO.
need('out["historical"]' not in read(cpp),"eager historical query restored")
request=segment(read(cpp),"QVariantMap GameHandler::kibitzerRequestHistoricalReference(","bool GameHandler::kibitzerSetPreflopConfig(")
need(request.index("HistoricalPreference::permitsLookup(m_kibitzerHistoryPreference)")<request.index("kibitzerHistoricalEvidence("),"lookup before consent")
need(request.count("kibitzerLiveContext()")>=2,"missing request context guards")
need(read(cpp).count("kibitzerHistoricalEvidence(")==2,"unexpected historical caller")
pref=read("src/gui/qt6-qml/cpp/historical/preference.h")
need('historicalReferencePreferenceV1' in pref and 'settings.sync()' in pref and
     'HistoricalPreference::read(settings)' in read(cpp) and
     'HistoricalPreference::save(settings,requested)' in read(cpp),"missing preference persistence")
need('kibitzerRequestHistoricalReference(context)' in read(qml) and 'visible: kb.historyPreference!==2' in read(qml),"missing on-demand or disabled UI guard")
need('historyPopup.evidence=result' in read(qml) and 'evidence=({})' in read(qml),"missing explicit result lifecycle")
need("executedJournalValid" in read(cpp) and "kibitzerLiveContext()!=context" in read(cpp),"staleness gate missing")
need("historyPopup.evidence.current_state" in read(qml) and "readonly property var examples: evidence.examples" in read(qml),"GUI not live-result driven")
need("pluribus-live-observations.sqlite" in read("src/gui/qt6-qml/CMakeLists.txt"),"full index missing")
# Protect the existing educational engine and popup implementation against
# accidental removal. Direct OUTS must use the existing on-demand function.
need(segment(read(cpp),"QVariantMap GameHandler::kibitzerExplainDraw(","QString GameHandler::kibitzerLiveContext()")==
     segment(base(cpp),"QVariantMap GameHandler::kibitzerExplainDraw(","QString GameHandler::kibitzerLiveContext()"),"draw calculation regression")
need("id: directOuts" in read(qml) and "onClicked: kb.openOuts()" in read(qml),"direct OUTS missing")
print("Baseline gate passed: "+BASE+"; "+str(len(changed))+" allowed changed files; AUTO page/API/implementation byte-identical; obsolete UI/runtime retired.")
