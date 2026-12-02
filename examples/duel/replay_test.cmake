# A match of two players recorded as it runs, each player's machine keeping the match and its own side of it, then
# shown again with no window from each player's side (tide/run.h: --record-match, --replay-match, --replay-player,
# --replay-side), in DIR.
#
#   cmake -DPROGRAM=<duel> -DDIR=<folder> -P replay_test.cmake

file(REMOVE_RECURSE "${DIR}")
file(MAKE_DIRECTORY "${DIR}")

function(duel expected)
    execute_process(COMMAND "${PROGRAM}" ${ARGN} WORKING_DIRECTORY "${DIR}"
        RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE err)
    set(said "${out}${err}" PARENT_SCOPE)
    message("--- duel ${ARGN}\n${out}${err}")
    if(NOT code EQUAL expected)
        message(FATAL_ERROR "duel ${ARGN} ended with ${code}, not ${expected}")
    endif()
endfunction()

function(says pattern)
    if(NOT said MATCHES "${pattern}")
        message(FATAL_ERROR "it should say '${pattern}', and said: ${said}")
    endif()
endfunction()

function(written)
    foreach(file ${ARGN})
        if(NOT EXISTS "${DIR}/${file}")
            message(FATAL_ERROR "${file} wasn't written")
        endif()
    endforeach()
endfunction()

# Both players move, aim and fire, and each machine takes a picture of the match
file(WRITE "${DIR}/play.txt" "30 key d down
30 player 2 key a down
60 mouse 250 50
60 player 2 mouse 50 60
70 button left down
72 button left up
90 player 2 button left down
92 player 2 button left up
100 key d up
130 player 2 key a up
150 key a down
160 capture live.png
170 quit
")
duel(0 --players 2 --script play.txt --size 320 180 --record-match duel.recording)
says("the match is recorded in duel-1.recording: [0-9]+ ticks")
says("the match is recorded in duel-2.recording: [0-9]+ ticks")
says("this player's side of it is in duel-1.side: [0-9]+ frames")
says("this player's side of it is in duel-2.side: [0-9]+ frames")
written(duel-1.recording duel-2.recording duel-1.side duel-2.side live-1.png live-2.png)

# The host's recording shown from the other player's side, with nothing of that player's machine: a tick a frame
# to its last, every one the recording's, and the picture of the last
file(MAKE_DIRECTORY "${DIR}/other")
duel(0 --replay-match duel-1.recording --replay-player 2 --capture other/last.png --size 320 180)
says("duel-1.recording: shown from player 2's side: SAME: [0-9]+ ticks \\(0 to [0-9]+\\)")
written(other/last.png)

# ...and with that player's side, which their own machine kept: its frames are the run's, to its last
file(WRITE "${DIR}/seen.txt" "160 capture seen.png\n")
duel(0 --replay-match duel-1.recording --replay-side duel-2.side --script seen.txt --size 320 180)
says("with player 2's side, [^\n]*duel-2.side: [0-9]+ frames, showing ticks [0-9]+ to [0-9]+")
says("duel-1.recording: shown from player 2's side: SAME: [0-9]+ ticks")
written(seen.png)

# A player's own recording finds the side beside it, and a run's --frames ends it early
duel(0 --replay-match duel-2.recording --frames 60 --size 320 180)
says("with player 2's side, [^\n]*duel-2.side")
says("shown from player 2's side: SAME: [0-9]+ ticks \\([0-9]+ to [0-9]+\\), stopped there")

# A side that is another player's than the one asked for, one that isn't there and one that isn't a side are
# refused, saying why, before anything runs
duel(2 --replay-match duel-1.recording --replay-side duel-2.side --replay-player 1 --size 320 180)
says("NOT REPLAYED: the side is player 2's, and --replay-player says 1")
duel(2 --replay-match duel-1.recording --replay-side missing.side --size 320 180)
says("missing.side: NOT REPLAYED: the file can't be opened")
duel(2 --replay-match duel-1.recording --replay-side duel-1.recording --size 320 180)
says("NOT REPLAYED: it isn't a player's side of a match")
duel(2 --replay-side duel-2.side --frames 3)
says("they go with --replay-match <file>")

# Without them, the recording is only checked, as before: no frames, no pictures
duel(0 --replay-match duel-1.recording)
says("duel-1.recording: SAME: [0-9]+ ticks \\(0 to [0-9]+\\)")
