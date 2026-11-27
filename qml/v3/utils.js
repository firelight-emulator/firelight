.pragma library

function formatSecondsHHMMSS(totalSeconds) {
    const hours = Math.floor(totalSeconds / 3600);
    const minutes = Math.floor((totalSeconds % 3600) / 60);
    const seconds = totalSeconds % 60;

    // Pad single digits with a leading zero
    const paddedH = String(hours).padStart(2, '0');
    const paddedM = String(minutes).padStart(2, '0');
    const paddedS = String(seconds).padStart(2, '0');

    return `${paddedH}:${paddedM}:${paddedS}`;
}