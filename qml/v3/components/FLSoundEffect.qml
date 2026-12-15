import QtQuick

// The samples are decoded once, when the source is set, and mixed into the app's single output stream, so a sound is
// never waiting on an audio device to wake up and overlapping triggers add rather than cut each other off
QtObject {
    id: root

    property url source
    property real volume: 0.5
    property bool muted: false

    // How many plays can overlap before the oldest is recycled; scrolling fast
    // enough to outrun the tail of the sound needs more than one
    property int voices: 4

    property real repeatGain: 0.3

    // How far each play is pitched from the recorded pitch, as a fraction: 0.06
    // picks somewhere between -6% and +6% every time. 0 plays it untouched
    property real pitchVariation: 0

    // Whether this sound needs a person's input behind it. False for one the app makes on its own
    property bool requiresInput: true

    readonly property bool ready: root._clipId >= 0

    property int _clipId: -1

    onSourceChanged: root._clipId = UiSoundPlayer.isRunning() ? UiSoundPlayer.registerClip(root.source) : -1

    function play(autoRepeat: bool) {
        root._send(autoRepeat, root.requiresInput);
    }

    function claim() {
        UiSoundPlayer.claim();
    }

    function playClaimed() {
        root._send(false, false);
    }

    function _send(autoRepeat: bool, arbitrated: bool) {
        if (root.muted || root._clipId < 0) {
            return;
        }

        const gain = root.volume * (autoRepeat ? root.repeatGain : 1);
        const spread = root.pitchVariation;
        const pitch = spread > 0 ? 1 + (Math.random() * 2 - 1) * spread : 1;

        if (arbitrated) {
            UiSoundPlayer.request(root._clipId, gain, root.voices, pitch);
            return;
        }

        UiSoundPlayer.play(root._clipId, gain, root.voices, pitch);
    }

    // Fades out every voice this sound is currently playing
    function stop() {
        if (root._clipId < 0) {
            return;
        }

        UiSoundPlayer.stop(root._clipId);
    }
}
