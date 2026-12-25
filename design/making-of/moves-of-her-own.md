# Moves of her own: the side step, the jumps, the leap

**2026-12-24.** The aim: a side step that looks natural and is easy to use, part of how she moves; a longer leap that isn't stiff; a jump that doesn't wobble.

- Before: the disc has no jump and no real side step for her. The first version pushed the running pose through the air and slid the fighting
  steps over the floor. Measured: the feet slid 139 cm in one side step, and in a jump she hung frozen in one picture of her run.
- First all 2,709 motions of the disc were searched by numbers (flight, crouch, lean, split). The imps have side steps, Joshua kicks while he
  jumps, nobody jumps as a grown girl would. So the moves are made by rule: a plan of where the body goes and where each foot stands, and the
  legs are bent to it. A foot on the ground can't slide, because the plan doesn't move it.
- The order of a side step was the hardest part: hips first, the weight onto the outer foot, the arms and the head late. With everything at
  once it looked like a puppet that is pushed.
- Mistakes: at first she counted her standing foot as still in the air for one step, and the run dragged it half a metre. Then a foot was compared
  with a standing pose that our own lean had tilted 10 cm back. Both were invisible in the pictures and plain in the numbers.
- In the crowd the leap didn't start at all. The game names her herself, not the enemy, when she touches a figure, so "may she pass him?"
  was asked about the wrong person.
- What it became: side step 3 cm of sliding, jump 5.5, leap 5.7 and nearly five metres for half of her breath.

## The step back

**2026-12-25.** Played, the step back still needed work.

- Before: a walking pose pushed backwards, the feet slid 125 cm, and she stood for ten steps before she could strike.
- Now the hips leave first, so for a moment she leans towards the one she steps away from. The front foot pushes, the back foot reaches far
  behind her, the weight sinks onto it. The feet slide under 2 cm and a blow may follow from the ninth step.
- The feet first stood in the air on a slope. The game has two floors: a flat one for the enemies and the real ground. The wrong one had been taken.
  The measuring tool had the same mistake and called a clean step a slide of 118 cm.
- In first person the low step was a mistake: the view stays level, so her hands sank out of it. There only her legs do the step now.
- A long search went to a jolt of the hands that exists only when the test game runs faster than play. Pictures of first person are taken at real speed since.
- A test found that she stood still when she stepped straight at an imp who touched her. She slips round him now.

## Through a door

**2026-12-25.** The door already knew her pace, but it flew open before anything touched it, and she ran through like a ghost.

- The place of the leaf is read from the door itself, every step, so her hand lies on it while it turns, whichever way the hinge is.
- Walking, the hand leads the leaf and she makes herself small. Running, one arm pushes it and swings back into the run. Sprinting, she turns her
  shoulder to it, it stops her for a moment, and she needs two strides to have her feet again.
- In first person a shoulder can't be seen. There it is always a hand, as high as her shoulder, so that it is in the picture.
- An hour's puzzle: nothing of it showed at first. While a door has her she isn't "the player" for the game but one of the figures of the scene.

## Feet that stand

With the weapon up she had always glided: in one and a half seconds of walking backwards or sideways a "standing" foot slid over a metre.

- The motions of 2006 shuffle, they never lift a foot. So now the foot on the ground stays where it is, and the other one gets a real step.
- The same rule helps a blow, turning round, lowering the weapon and stopping out of a run.
- Slides before and now: back 117 and 1 cm, left 110 and 7, right 108 and 1, forward 60 and 4, stopping 34 and 6, lowering the weapon 20 and 1.

## The side step again: stiff (2026-12-25)

Played, the side step looked a little stiff, and the jump from standing still looked right. The numbers were clean already (she answers at once, no foot slides), so numbers of that kind don't show it.

Found by reading, not filmed yet: with her fists or a weapon up the arms get a weight of zero in the step, and what hangs behind her pulls them with a fifth of its strength. She steps with her legs under a guard that is frozen,
and in a fight the guard is nearly always up. With her hands down the arms do move, but left is a mirror of right, and every step is the same. The jump has what the step lacks: a dip, shoulders that come late, arms that balance.

Next: film the step in all its kinds beside the jump, then give it that in small (the free arm out, the shoulders late, a soft landing, her head on whoever she steps away from, no two alike). How soon she answers, how far, the time without being hit
and the breath stay. A new number in tools/joints.py: how much her upper body takes part.

**Why the way gets stuck, so far.** Played with a pipe up, the stick turned from left to right while something else ran. Under the fixed cameras, after a blow, she walks on to the old side (31 cm left instead of right). `moveAttackStance` in
maglifepcmove.cpp takes a new way only in a step in which the stick has just changed, and during a blow nobody asks it; `moveFree` is built the same and wasn't tried. After a shove and after a step it was right.
In the view behind her all of these were right.

**Too wide, in numbers (calculated from the plan, not measured on her):** her feet are up to 140 cm apart in the side step and 97 in the step back, because the first foot goes the whole way before the other one leaves the ground.
With the other foot leaving at step 3 and landing at 9 it is about 104 and 72, with three or four steps in the air: a small hop, like the jump. Reach, answer and the safe time stay.

## Light feet (2026-12-25)

**The stuck way, seen.** The same on purpose: left, a blow, down held before it is over. She went left for all 50 steps, until the test let go.

**One hop instead of a stride.** Feet hip-wide and 135 cm in 13 steps don't go together on the ground. Two pairs of tiny steps would be eleven footfalls a second, which is a cartoon. So it is one low hop: both feet leave almost together, both land
almost together, and her hips dip before and after. How far, how quickly and how safe stay.

**Walking without the motion.** The walks of 2006 have the wide stride and the drag in them, and each change of the way begins the motion anew. The idea that solved all of it at once: play no walk. She keeps the motion she stands in, weapon and all; her body goes at
one even pace, and each foot simply goes where it will be needed next. All eight ways, and every way between them, are the same thing.
A bonus nobody asked for: through her own eyes the weapon no longer pumps towards the picture and back while she walks.

## Turning round with the weapon up (2026-12-25)

**First look, then build.** By the code the key worked with the weapon up, and under the fixed cameras it did: eleven steps, half round. Through her own eyes the picture turned softly, but her body was round in the first step and then swung 24 degrees past it
and back. With the stick held she didn't turn at all: only the stick's meaning was turned, so she walked away backwards. And a blow pressed while she turned was simply gone.

**Two feet, one place.** Half a turn on the spot sends each foot to where the other one stands. The first try let the foot on that side go first, always; it landed 15 cm beside the other and her body had to follow over it: 32 cm away from where she had begun, and in some
turns with her legs crossed, because one line that chose the side was only read in the first step, and a step isn't always drawn. Now all four ways are tried on paper before she moves (either foot first, on either side of the other), and the one that moves her least
without crossing her legs is taken: 5 to 13 cm, two steps, no third to put it right.

**Who goes first?** Her head. She looks round, her shoulders come after it, her hips last. Someone who hears steps behind her does it that way.

**The weapon that sinks.** Holding an iron pipe up beside an empty yard for a minute looks like a statue. Now it sinks after a good second. It comes up when somebody is near, but not for one behind a wall: her arms would tell the player what she can't know.
