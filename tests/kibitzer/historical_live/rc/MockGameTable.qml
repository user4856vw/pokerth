import QtQml
QtObject {
    property int kibitzerHistoryPreference: 0
    property int kibitzerMonteCarloRuns: 2500
    property int kibitzerThreeBetPercent: 6
    property int kibitzerShortStackAdjustment: 0
    property bool spectating: false
    property bool myTurn: true
    property bool awaitingMyAction: true
    property var kibitzerReview: ({entries:[]})
    property var kibitzerProgress: ({totalHands:0})
    property var kibitzerOpponentRanges: []
    property string context: "hand1"
    property var board: []
    property int requests: 0
    property int draws: 0
    property int saves: 0
    property string resultStatus: "unsupported_scope"
    signal gameIdChanged()
    signal handNumberChanged()
    signal canActChanged()
    signal waitingForNextHandChanged()
    signal minRaiseAmountChanged()
    signal maxRaiseAmountChanged()
    signal kibitzerPreflopConfigChanged()
    signal playersChanged()
    signal boardCardsChanged()
    signal boardCardCountChanged()
    signal phaseTextChanged()
    signal callAmountChanged()
    signal totalPotChanged()
    signal kibitzerRangesChanged()
    function isLocalGameRunning(){return true}
    function kibitzerRecentDecisions(n){return []}
    function kibitzerLiveContext(){return context}
    function kibitzerAdvice(){
        return {status:"ready",liveContext:context,hero:"As Js",heroCodes:[38,35],boardCodes:board,
            phase:board.length===0?"Preflop":board.length===3?"Flop":board.length===4?"Turn":"River",
            headline:"Check",opponents:2,rangeStatus:"baseline",equity:0.3,required:0.2,
            win:0.3,tie:0,samples:2500,explanation:"Test",activeRanges:[]}
    }
    function kibitzerSetHistoryPreference(p){saves++;kibitzerHistoryPreference=p;return true}
    function kibitzerRequestHistoricalReference(c){
        requests++
        if(c!==context||kibitzerHistoryPreference!==1)return {status:"stale"}
        return {status:resultStatus,dealt_seats:10,message:"Only six dealt seats supported",scope:"Cash-game evidence",
           examples:resultStatus==="observations"?[{state:{hole:["As","Js"],board:[],street:"preflop",position:"BTN",pot_committed_bb:1.5,call_bb:1,behind_bb:100,active_count:3,opponents:[],public_prefix:[]},action:"call",paid_bb:1,actor:"test",source_id:"test#1",hand:"test.phh",same_line:true}]:[],
           matching_decisions:1,distinct_hands:1,session_groups:1,pseudonyms:1,exact_line_count:1}
    }
    function kibitzerExplainDraw(a){draws++;return {status:"ready",boardCount:board.length,nominalOuts:9,unbeatableOuts:4,beatableOuts:5,nextCardProbability:9/47,madeCategory:0,actualOpponents:2,modeledOpponents:1,nextCards:[]}}
    function advance(nextContext,newBoard){context=nextContext;board=newBoard;handNumberChanged();boardCardsChanged()}
}
