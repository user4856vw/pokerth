// Run actual QML JavaScript function bodies in a small mock of the live
// bridge. This tests refresh/invalidation semantics, not Qt signal delivery.
const assert=require("node:assert/strict");
const fs=require("node:fs");
const vm=require("node:vm");
const source=fs.readFileSync("src/gui/qt6-qml/components/KibitzerPanel.qml","utf8");
let current="game1-hand1-preflop", reads=0, closes=0, mutateDuringRead=false;
const popup=()=>({visible:true,close(){this.visible=false;closes++}});
const ctx={
    myTurnNow:true,visible:true,advicePending:true,advice:{status:"unavailable"},
    liveExplanation:true,explanationPopup:popup(),betPopup:popup(),historyPopup:popup(),
    betContext:null,debounce:{stop(){},restart(){}},
    GameTable:{
        kibitzerLiveContext(){return current},
        kibitzerAdvice(){reads++;const liveContext=current;if(mutateDuringRead)current="changed-during-read";return {status:"ready",liveContext}}
    }
};
vm.createContext(ctx);
for(const name of ["sameContext","currentAdvice","invalidateAdvice","refreshAdvice"]){
    // Top-level QML functions end at their original four-space indentation.
    const re=new RegExp("    function "+name+"\\([^\\n]*\\) \\{[\\s\\S]*?\\n    \\}");
    const m=source.match(re);assert.ok(m,name);vm.runInContext(m[0],ctx);
}
assert.equal(ctx.currentAdvice().liveContext,current);assert.equal(reads,1);
ctx.invalidateAdvice();assert.equal(closes,0);assert.equal(reads,1);
current="game1-hand1-turn";ctx.invalidateAdvice();
assert.equal(ctx.advice.status,"unavailable");assert.equal(closes,3);
assert.equal(ctx.currentAdvice().liveContext,current);assert.equal(reads,2);
// Same street, changed opponent or range or price: click-time validation
// catches a missed signal too.
current="game1-hand1-turn-new-price";
assert.equal(ctx.currentAdvice().liveContext,current);assert.equal(reads,3);
ctx.liveExplanation=false;ctx.explanationPopup=popup();
current="game1-hand2-preflop";ctx.invalidateAdvice();
assert.equal(ctx.explanationPopup.visible,true); // saved review survives
mutateDuringRead=true;assert.equal(ctx.currentAdvice(),null);
mutateDuringRead=false;current="";assert.equal(ctx.currentAdvice(),null);
ctx.myTurnNow=false;assert.equal(ctx.currentAdvice(),null);
console.log("LIVE_ADVICE_FRESHNESS_PASS");
