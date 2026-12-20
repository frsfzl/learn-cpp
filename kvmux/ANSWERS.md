1. predictions:

Part 1:
construct a
COPY b

Part 2:
move c
a.name() is now: (moved-from)

Part 3:
construct d

Part 4:
construct e

Part 5:
move f

Part 6:
construct g
COPY h

Part 7:
COPY assign b
move assign b

Part 8:
COPY c
keep() got c
move c
keep() got c

Part 9:
construct v1
move v1
destroy (moved-from)
construct v2
move v2
destroy (moved-from)
construct v3
move v3
destroy (moved-from)
9b: end of scope
destroy v3
destroy v2
destroy v1

Part 10:
construct r1
COPY r1
destroy r1
construct r2
COPY r2
destroy r2
construct r3
COPY r3
destroy r3
10b: end of scope
destroy r3
destroy r2
destroy r1

Part 11:
construct p
move p
destroy (moved-from)
construct q
11b: end of scope
destroy q
destroy p

Part 12:
disk on fire
std::exception
std::exception
still on fire

2.
3.
4.
5.
