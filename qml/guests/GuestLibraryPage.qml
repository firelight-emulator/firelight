import QtQuick
import Firelight 1.0
import QMLFirelight as New

New.FLPage {
    LibraryPage {
        anchors.fill: parent
        currentEntryId: EmulationService.currentEntryId

        onStartGame: entryId => {
            if (!EmulationService.isGameRunning) {
                EmulationService.loadEntry(entryId);
                return;
            }

            closeGameDialog.openAndDoOnAccepted(() => {
                EmulationService.stopEmulation();
                EmulationService.loadEntry(entryId);
            });
        }

        FirelightDialog {
            id: closeGameDialog
            text: "You're currently playing:\n\n" + EmulationService.currentGameName + "\n\nDo you want to close it?"
        }
    }
}

