# Bare hands through her own eyes

25 December 2026. Through her own eyes, fighting with bare hands looked bad, and everything happened too low.

The pictures showed why. The blows of the disc go to the height of an imp's head, and they were made to be seen from far away. From her own head that is the lower
edge of the picture: limp open hands, blows that went off to the side at hip height, and at the kick both arms flew out of the picture and no leg was to be seen.

**The hands get a way of their own in the picture.** `src/ror15/fists.def` says for the guard and each blow where a fist is, in centimetres from her eye: right,
down, ahead. The arm is bent to it with the length it has, the shoulder stays outside of the picture, so there is never a cut end. When a blow counts and how long it
takes is as before. In the row the two hands take turns, in the kick her shoe comes up into the picture, and the picture goes along by about one degree.

**A fist needs joints.** The disc has one bone for all four fingers. Folded, it looked like a paddle, whatever the angle. The hands of our own (switched off so far) make a
real fist, so bare hands in first person use them, and only there.

Everybody else sees the old moves: from behind and in the classic view nothing has changed.

## The second time: she is no boxer (2026-12-25)

She is frightened and fights for her life; right, left, right is a machine. And looking down at somebody, a kick should be a stomp. The pace was right, the picture was wrong. A look at the log showed how wrong: outside of first person her "punch" at an imp
had been the disc's low kick all along, always the same one, because the disc chooses by his height.

**Ten looks, one clock.** A place in the row (it opens, goes on, ends) has its times, its reach and its damage; the looks only decide how she moves in that time: a jab with
her head turned away, a slap, a poke at his eyes; the other hand, a backhand, an elbow, both fists from above; a wild swing, a hammer blow, a knee. Which one comes is weighed by
where he stands, how small he is, how close, and how frightened she is. Never the same one twice running. All of it is in `src/ror15/brawl.def`, one line each.

**Poses by rule.** No blow is a recorded motion. Three moments are written down for each (drawn back, out, past), as centimetres and degrees, and the way between them is worked
out from wherever she is. So one blow goes on from where the last one ended, and two of them are never quite alike.

**Mistakes, and what they taught.**
- The first kick stuck her thigh straight through the closed coat. The cloth has bones of its own; the front of the coat now lies on the leg that comes up, and the hem hangs down.
- She stomped over him, again and again. He was still falling, and the disc says "he lies there" only a second after his back is on the floor. Now she looks at his chest and hips,
  and goes after him while he slides back.
- The blood came out of the imp's belly while her fist was in his face: the disc knows one place for everybody, forty centimetres over the floor. It now starts where he was touched.
  From a face half a metre before her eyes the old amount covered the whole picture, so bare hands draw a third of it, and an open hand none.
- The new row was too fast: 3 steps to the touch instead of 7. It looked the same on single pictures; only the same hammering on the button, with the switch on and off, showed it.
- An elbow at an imp goes over his head. Small ones get both fists from above, or the knee.
- Over the shoulder everything against a small one happened at the lower edge of the picture. The view goes down to him by twenty degrees now, and one sees the stomp.

**A tool came out of it.** `tools/looks.py` shows one move from every camera on one sheet: her eyes, over the shoulder, from the side, from the front, from above, from far away.

**Then the same in real rooms** (`looks.py --spot`): the narrow hallway, the classroom, the hall, the attic, a small bedroom. An open field had hidden four faults.
- With an imp hanging on her coat the view over her shoulder went once round the two of them in two and a half seconds, though nobody touched the mouse. It wanted him in the middle
  of the picture while standing 65 cm beside her, and at 50 cm that place doesn't exist. Now it goes only as far aside as it can, and nearer behind her when he is near.
- In a hallway her back filled the picture and hid the one she fought. With a wall right behind it the view now rises and looks over her shoulder from above.
- Her fist went into the wall and her shoe through the door. A hand and a foot now stop where the room does.
- He walked into her blows until his head was in her chest. When he comes that near she gives way half a step while she strikes, which suits a girl who is afraid.
- The attic keeps one fault: its beams are only painted, no wall for the camera, and one of them can stand between the view and her.

**The push was a weak blow.** The design said "no damage", the code took a quarter. An imp with hardly any life left died from being pushed. It takes nothing now.

**The story under it.** `tools/story.py 2 fights` reads from the scripts which fights the story waits for: chapter 1 has none, not one enemy. Chapter 2 waits for the first imp in the hall
and for those at the statue, chapter 3 for three imps in one room and for the first boss. `tests/play/story-fights.txt` and `story-boss.txt` end them with a kick, a stomp and a punch, and look whether
the story goes on.

## The third time: her body (2026-12-25)

The entrance hall, view behind her, Cross pressed as quickly as a hand can, nobody there: her body was wrong.

**What was wrong.** The ten looks were poses written by hand, three moments each, and a hand doesn't make a body. Filmed from the side one saw it at once: with nobody before her she struck at her own
belly, the hammer blow ended between her knees, the slap in a hand bent up as if she waved, her back folded at the hips, and the arm that didn't strike stayed stuck before her. They had been judged against
a small imp only, one single blow at a time, from cameras that stood still. In the tests nobody ever struck at the air. Players do.

**What it is now.** The disc has six blows for knife and pipe besides her own punch, each in three or four heights, all from the same stance: made by people who knew how a body moves. The game only loads those of
the weapon she carries. Now they are read once more beside it, and her empty hands get them: the sweep of the knife is the back of her hand, the same one played backwards is the slap, the pipe from above is
the hammer blow or both fists, the last heavy swing of the pipe is the wild one. For the left hand the pose is turned round as in a mirror, from the hips up; her feet stay where they stand.
Our own beat stays: how soon a blow counts, how far it reaches, what it costs him is as before.

**Our part on top of it.** She draws back a little further than the disc, turns her face behind her own shoulder until she is used to it, puts her weight into it, and no two blows lean or turn quite alike. The disc chooses
between three heights; here it goes smoothly from one to the next with the height of his face. Nobody there: the face of somebody as tall as she is.

**Mistakes, and what they taught.**
- On the disc her fingers hang half open in a blow. In 2006 nobody saw it from that far away. They are closed now, as in her stance.
- He bends down when he is hit, and she bent down after him, until her head was in his. She keeps the height she struck at.
- The knee was the first half of her kick, and playing on made a kick of it. It goes up and the same way back, with the foot under her.
- An elbow, a knee and both fists into the air look foolish. Without anybody before her those don't come.
- The test for "never the same one twice" counted since the game had been opened, also what other tests had ordered. A room of a test begins clean now.

**Learned for good:** a move is looked at as the player does it: over and over, quickly, at nobody, and with the picture turned round to her side.

## Her dress, and the shove that always works (2026-12-25)

In the same hall: her leg went through the dress when she kicked, and the push was a button that sometimes did nothing.

**The dress.** Its cloth has fourteen bones, and on the disc somebody moved every one of them by hand, in every single motion. Our kick was our own: it turned the first bone of the cloth and left the others, so the
thigh came through. The kick, the kick at the shin and the knee are now the disc's own low kick with its cloth, and the stomp is the disc's stomp, with her left foot. Where our part changes the leg (nearer, lower, to him) the
front of the skirt is lifted: no bone of it comes nearer to the middle of her thigh than in the kick of 2006, 9 to 11 cm. That rule holds for every move of ours that lifts a leg. And a frightened girl in a dress kicks low: the
closer he stands, the lower her foot, so her knee isn't drawn up to her chest.

**The shove.** Triangle was two buttons in one: push whoever stands there, otherwise call Brown. When nobody was right before her, or she was in the middle of a blow, it did nothing, and so nobody could learn it. Now:
- fists or a weapon up: always. Nobody there: she goes after her own hands, a little off balance, and it costs what a push costs, no breath. Whoever is in reach of her hands is pushed, also one at her side;
- hands down: the same, when somebody is near or Brown isn't with her. Only with Brown there and nobody near it is his order to search, as in 2006;
- pressed during a blow it is kept, and comes as soon as the blow has counted.

The sign with the button stays through her blows until she has used it four times: between two blows there was no time to read it. The drawing counted as known when she had pushed out of a block, with another button; now only by its own.

**Mistakes, and what they taught.**
- Through her own eyes the stomp held her foot up before her face until the end, and the knee filled the picture. It goes down to where the foot really is, on him. The first two repairs were about the way back and changed nothing: the pictures were the
  same, and that was the hint.
- The game still thought of the one who had lain there before, and a push became a stomp. It showed only when one test followed another.

## Her wrist (2026-12-25)

With the knife up, in room 1:178, her wrist was bent wrongly. At rest the sleeve met the hand at an odd angle; in the stab the hand
turned away behind the sleeve, and neither hand nor knife was to be seen.

**Measured before it was mended.** The angle between forearm and hand, for every weapon: in her own moves never more than 73 degrees, in the picture 95 with the knife and up to 138 with the pipe.
The left hand stood at 103 all the time and nobody had said so yet: it was below the edge of the picture. It was no fault of the last days. Since the view through her own eyes has lifted arms, the shoulder has been put
outside of the picture and the elbow "down and a little outwards", and the hand kept the turn her move gave it. Nobody had asked what the wrist between them has to do for that.

**The arm comes to the hand, not the other way round.** Now the forearm is laid as it lies in her move, and only what the view forbids is taken away: the elbow doesn't come up before her eyes, and the shoulder
stays outside of the picture. With a weapon at rest nothing is left of the fault, because nothing forbids her own pose. In a blow far ahead her arm is too short for both; there the hand gives way, and what it
holds goes with it.

**Mistakes, and what they taught.**
- The first try bent the wrist rightly, and the white cuff came through the sleeve: the forearm was rolled round itself, by the rule that keeps an elbow an elbow. The roll now comes from her move too, and what is left of it goes to the
  shoulder, where nobody looks.
- Then the sleeve was pinched at the elbow like a sweet paper. The upper arm still went its own way. Turned along with the forearm, all three are one arm again.
- The first number for the test was the one the mend itself had reckoned with, so it could never have been wrong. It is now read off the bones she is drawn with (`body.wrist`).
- In room 1:178 itself, a natural bend was still not enough: a stab goes straight away from her eyes, and even a wrist bent by 40 degrees lies behind its own sleeve. With a knife it now bends by 22 at most in the picture. With
  a pipe the same number took the weight out of the blow (the head of the pipe no longer came down), so there it stays 40.
