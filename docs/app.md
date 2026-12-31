# The app, and how we test

<picture>
  <source media="(max-width: 600px) and (prefers-color-scheme: dark)" srcset="../pictures/testing-phone-dark.svg">
  <source media="(max-width: 600px)" srcset="../pictures/testing-phone-light.svg">
  <source media="(prefers-color-scheme: dark)" srcset="../pictures/testing-dark.svg">
  <img alt="A girl stands before a picture on an easel and rings the moon in it, because the real one is full. A dog watches. Behind them three pictures hang on a line, two of them with a tick." src="../pictures/testing-light.svg" width="830">
</picture>

We build 1.5 with an app of our own. Since 31 December 2026 the app and the game are one program. You start in the Salon, where Jennifer waits, and play from there. **F3**, or Select held, opens the Workshop beside the running game.

Much of what this page shows is in the download too. The films of a fault, the hidden games and the television need our tools, and stay with us.

## Everything in one window

**Saves** are photos: click one, and she stands there again. **Rooms** is a map of the game, drawn while we walk through it. In **Build** you take furniture from a strip of small pictures and set it down in the room. **Debug** stops the game, lets it go on step by step, or slows it down.

<img alt="Three pictures of the app. Above: a room to furnish, with a strip of small pictures: a garden gate, a sewing machine, a cage. Below: the map of a chapter with a number for each room, and the game at half speed with green lines where the walls are." src="../pictures/shots/app-build.jpg" width="830">

## One key, when something feels wrong

In the download F12 keeps the moment beside your saves. In the Workshop, under Saves, "Something wrong?" fills in a form for GitHub, and you look it through and send it yourself. This is what happens when we press it:

You play, and something isn't right. Press **F12**. The game stands still at that very moment.

1. **Say what it was.** Choose one of six words or write your own. If you like, draw a ring round the spot.
2. **Play on.** The last thirty seconds are kept: a save, every button, and the picture.
3. **It becomes a film.** In the background a hidden game plays it again and films it at full, half and quarter speed.
4. **It comes back to you.** What is mended says "fixed: have a look", with before and after side by side. **Good now** or **Still wrong**: only the one who plays may say so.

<img alt="Above: the game stands still. A slate asks what it was, somebody has written: The picture hangs askew, and a chalk ring is drawn round it. Below: the list of what was reported, and one place before and after. Before, nothing is seen through the window. After, the yard is there." src="../pictures/shots/app-reported.jpg" width="830">

## The games nobody sees

- **More than 350 small tests** play the game by themselves, in hidden windows and without a sound: a door, a blow, a boss. The longest ones play chapters 1 to 3 from start to end.
- **An old television** in the app shows them while they run.
- **What causes it?** For a reported moment a hidden game switches off what we have added, first everything, then half of it, and so on. That often shows which part changes the spot. Whether it is the fault, a person decides.
- **Never again.** What you have called good is played again with every full round of tests. If it can be measured and it is back, we hear about it.

<img alt="Left: a wooden television with a test on its screen: she fights somebody with an animal's head. Below it small pictures for the other channels. Right: one spot by a glass door, as it was, with everything of ours switched off, and from the left, the right, above and close by." src="../pictures/shots/app-tests.jpg" width="830">

A replay isn't magic. With enemies in the room it never goes exactly the same way twice, and then the film says so.

**One page only says thank you,** to wagrenier, who made RosePan.

<img alt="The window of ROR, our tool. A page called Thanks says: Built on RosePan, by wagrenier. A chart shows 237,196 lines of RosePan and 63,801 lines of 1.5." src="../pictures/shots/app.jpg" width="830">

*The code of the app lies in [src/ror15/ui](../src/ror15/ui). How to play: [the early version](play.md).*

*What you see in these pictures, the girl, the dog and the house, was made by Punchline. See [LEGAL.md](../LEGAL.md).*
