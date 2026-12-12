# The parking lot for games. It is empty on purpose: every game lives in games/ and the hub menu lists all of
# them from the start. A game moved here keeps the same contract and auto-discovery (built, unit-tested,
# smoke-tested) but the menu does not list it until `arCade --all` (see docs/DEFERRED.md).
# To park a game:  move games/<id> to deferred/<id>.   To bring it back: move it the other way and re-run CMake.
arcade_discover_games()
