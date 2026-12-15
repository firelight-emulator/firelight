import QtQuick
import Firelight 1.0

LibraryPage {
    currentEntryId: EmulationService.currentEntryId
    onStartGame: entryId => LegacyPlay.startRequested(entryId)
}
