import QtQuick
import QtTest
import "../../../../src/gui/qt6-qml/components" as Trainer
Item {
    width: 480; height: 850
    Trainer.KibitzerPanel { id: panel; width: 420; height: implicitHeight; openRequested: true }
    TestCase {
        name: "ActualKibitzerPanel"; when: windowShown
        function control(n){var o=findChild(panel,n);verify(o!==null,"Missing "+n);return o}
        function settle(){wait(250);tryCompare(panel,"advicePending",false,3000)}
        function test_userAgency(){
            settle()
            var history=control("historyPopup"), consent=control("historyPreferencePopup")
            var outs=control("directOuts"), historyButton=control("historyControl")
            compare(GameTable.requests,0); compare(outs.visible,false)
            verify(historyButton.visible)
            mouseClick(historyButton);tryCompare(consent,"visible",true)
            compare(GameTable.requests,0)
            consent.close();tryCompare(consent,"visible",false)
            compare(GameTable.kibitzerHistoryPreference,0)
            mouseClick(historyButton);tryCompare(consent,"visible",true)
            mouseClick(control("historyRetain"));tryCompare(history,"visible",true)
            compare(GameTable.requests,1); compare(GameTable.kibitzerHistoryPreference,1)
            compare(history.page,0); verify(history.height<400,"summary is not compact")
            history.close();tryCompare(history,"visible",false)
            compare(Object.keys(history.evidence).length,0)
            mouseClick(historyButton);tryCompare(history,"visible",true)
            compare(consent.visible,false);compare(GameTable.requests,2)
            GameTable.advance("hand2",[0,13,26]);settle()
            tryCompare(history,"visible",false);compare(GameTable.requests,2)
            verify(outs.visible)
            mouseClick(outs);var education=control("explanationPopup")
            tryCompare(education,"visible",true);compare(panel.educationPage,1);compare(GameTable.draws,1)
            education.close();tryCompare(education,"visible",false)
            panel.chooseHistoryPreference(2);tryCompare(historyButton,"visible",false)
            panel.requestHistory();compare(GameTable.requests,2)
            var mc=control("mcPopup");mc.open();tryCompare(mc,"visible",true)
            mouseClick(control("historyPreferenceEntry"));tryCompare(consent,"visible",true)
            mouseClick(control("historyRetain"));tryCompare(consent,"visible",false)
            compare(GameTable.kibitzerHistoryPreference,1);compare(GameTable.requests,2)
            GameTable.resultStatus="observations"
            mouseClick(historyButton);tryCompare(history,"visible",true)
            compare(GameTable.requests,3);compare(history.page,0);compare(history.examples.length,1)
            history.page=1;history.selectedExample=0;history.page=3
            verify(history.selected!==null)
            history.close();tryCompare(history,"visible",false)
            mouseClick(historyButton);tryCompare(history,"visible",true)
            compare(history.page,0);compare(history.selectedExample,-1)
            GameTable.advance("hand3",[0,13,26,1,14]);settle()
            tryCompare(history,"visible",false);compare(outs.visible,false)
            compare(GameTable.requests,4)
        }
    }
}
