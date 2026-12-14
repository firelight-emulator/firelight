.pragma library

// The arithmetic behind holding an arrow on a slider, kept as plain functions so the rate and the
// rounding can be tested without a window, and so neither depends on a style singleton

// A step of 0 or less is a slider with no steps to land on
function stepped(value, from, to, stepSize) {
    if (stepSize <= 0) {
        return value;
    }

    const steps = Math.round((value - from) / stepSize);
    return Math.max(from, Math.min(to, from + steps * stepSize));
}

function delta(direction, from, to, seconds, traverseMs) {
    return direction * (to - from) * seconds / (traverseMs / 1000);
}

function nudged(value, from, to, stepSize, direction) {
    const step = stepSize > 0 ? stepSize : (to - from) / 10;
    return Math.max(from, Math.min(to, stepped(value, from, to, stepSize) + direction * step));
}

function shouldReseat(storedValue, shownStepped, stepSize) {
    return Math.abs(storedValue - shownStepped) > stepSize / 2;
}

function atEnd(value, from, to, direction) {
    if (direction < 0) {
        return value <= from;
    }

    if (direction > 0) {
        return value >= to;
    }

    return false;
}

function shouldBump(alreadyBumped, value, from, to, direction) {
    return !alreadyBumped && atEnd(value, from, to, direction);
}

function heldDirection(leftHeld, rightHeld, lastPressed) {
    if (leftHeld && rightHeld) {
        return lastPressed;
    }

    if (leftHeld) {
        return -1;
    }

    if (rightHeld) {
        return 1;
    }

    return 0;
}
