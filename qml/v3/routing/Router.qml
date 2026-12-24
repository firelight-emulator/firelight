pragma Singleton

import QtQuick
import "routing.js" as Routing

QtObject {
    id: root

    readonly property var routes: Routing.ROUTES
    readonly property var transitions: Routing.TRANSITIONS

    function transitionFor(fromPath, toPath) {
        return Routing.transitionFor(fromPath, toPath, root.transitions);
    }

    property string path: ""

    // Where the last move came from, which is what a per-pair transition rule is matched against
    property string previousPath: ""

    property var params: ({})
    property var query: ({})
    property string matchedPattern: ""
    property bool canGoBack: false
    property bool canGoForward: false

    readonly property bool overlay: Routing.routeIsOverlay(matchedPattern, routes)

    // "none" | "push" | "replace" | "pop" — how the view should animate the move
    signal navigated(string transition)

    property var _guard: Routing.initialGuard()

    // A screen with unsaved work registers a function returning false to refuse to be left. Every
    // move asks it, whichever control asked for the move
    function setLeaveGuard(fn) {
        root._guard = Routing.setGuard(root._guard, fn);
    }

    function clearLeaveGuard() {
        root._guard = Routing.setGuard(root._guard, null);
    }

    function _allowed(kind, arg) {
        const result = Routing.attemptLeave(root._guard, kind, arg);

        root._guard = result.state;
        return result.allowed;
    }

    function resumePending() {
        const released = Routing.releaseGuard(root._guard);

        root._guard = released.state;

        if (released.pending === null) {
            return;
        }

        if (released.pending.kind === "navigate") {
            root.navigate(released.pending.arg);
        } else if (released.pending.kind === "replace") {
            root.replace(released.pending.arg);
        } else if (released.pending.kind === "back") {
            root.back();
        } else if (released.pending.kind === "forward") {
            root.forward();
        }
    }

    function cancelPending() {
        root._guard = Routing.forgetPending(root._guard);
    }

    property var _state: Routing.initialHistory()

    function navigate(rawPath) {
        var parsed = Routing.parse(rawPath);
        if (Routing.currentPath(_state) === parsed.path) {
            return false;
        }
        if (!root._allowed("navigate", rawPath)) {
            return false;
        }
        var from = Routing.currentPath(_state);
        var transition = Routing.inferTransition(from, parsed.path, routes);
        _state = Routing.pushHistory(_state, parsed.path);
        _apply(parsed, transition, from);
        return true;
    }

    function replace(rawPath) {
        if (!root._allowed("replace", rawPath)) {
            return false;
        }
        var parsed = Routing.parse(rawPath);
        var from = Routing.currentPath(_state);
        var transition = Routing.inferTransition(from, parsed.path, routes);
        _state = Routing.replaceHistory(_state, parsed.path);
        _apply(parsed, transition, from);
        return true;
    }

    function back() {
        if (!Routing.canGoBack(_state)) {
            return false;
        }
        if (!root._allowed("back", null)) {
            return false;
        }
        var from = Routing.currentPath(_state);
        _state = Routing.backHistory(_state);
        var to = Routing.currentPath(_state);
        _apply(Routing.parse(to), Routing.inferTransition(from, to, routes), from);
        return true;
    }

    function forward() {
        if (!Routing.canGoForward(_state)) {
            return false;
        }
        if (!root._allowed("forward", null)) {
            return false;
        }
        var from = Routing.currentPath(_state);
        _state = Routing.forwardHistory(_state);
        var to = Routing.currentPath(_state);
        _apply(Routing.parse(to), Routing.inferTransition(from, to, routes), from);
        return true;
    }

    function forget(path) {
        _state = Routing.forgetHistory(_state, path);
        canGoBack = Routing.canGoBack(_state);
        canGoForward = Routing.canGoForward(_state);
    }

    function isActive(prefix) {
        return Routing.isActive(path, prefix);
    }

    function match(rawPath, patternList) {
        return Routing.match(Routing.parse(rawPath).path, patternList);
    }

    function reset() {
        _guard = Routing.initialGuard();
        _state = Routing.initialHistory();
        path = "";
        params = ({});
        query = ({});
        matchedPattern = "";
        canGoBack = false;
        canGoForward = false;
        previousPath = "";
    }

    function _apply(parsed, transition, fromPath) {
        var resolved = Routing.resolve(parsed.path, routes);
        previousPath = fromPath === undefined ? "" : fromPath;
        path = parsed.path;
        query = parsed.query;
        params = resolved.params;
        matchedPattern = resolved.pattern;
        canGoBack = Routing.canGoBack(_state);
        canGoForward = Routing.canGoForward(_state);
        navigated(transition);
    }

    readonly property string currentRoute: path
    function navigateTo(rawPath) {
        return navigate(rawPath);
    }
    function goBack() {
        return back();
    }
}
