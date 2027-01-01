# Questions and answers

<picture>
  <source media="(max-width: 600px) and (prefers-color-scheme: dark)" srcset="pictures/questions-phone-dark.svg">
  <source media="(max-width: 600px)" srcset="pictures/questions-phone-light.svg">
  <source media="(prefers-color-scheme: dark)" srcset="pictures/questions-dark.svg">
  <img alt="A girl with a lantern and her dog look at each other under a big moon. Between them grows a question mark: a stem with thorns, and a rose as its dot." src="pictures/questions-light.svg" width="830">
</picture>

## When can I play it?

Soon, as an early version. There is no day yet: first we play chapters 1 to 5 from start to end and mend what we find. [How to play it](docs/play.md) is there already. Chapters 1 to 5 are the ones we work on. The later ones are there too, but we haven't tested them from start to end.

To hear of the next version, go to [the page on GitHub](https://github.com/Retr0Plus95/Rule-of-Rose-1.5) and choose **Watch**, **Custom**, **Releases**. Without an account there, a feed reader and [this address](https://retr0plus95.github.io/Rule-of-Rose-1.5/feed.xml) bring you what is new. The start page of the game says it too.

## How do I start it?

1. Download the file for your system and unpack it into a folder of its own.
2. Start **RosePan** in it (on Windows **RosePan.exe**).
3. It asks for your disc: an image of it (.iso), or a folder with everything that is on it. Your disc stays where it is, and nothing on it is changed.

## Which disc do I need?

Your own original disc of *Rule of Rose*. The American one (SLUS-21448) is the one RosePan is made for, and the only one we test with. Whether 1.5 will work with the European or the Japanese disc isn't settled yet.

## What does it run on?

Linux, the Steam Deck and Windows. We build and play it on Linux. The Windows version is a test version: it builds and starts, but nobody has played it through yet. Tell us how it goes.

## Do I need a PlayStation 2 or an emulator?

To play, no. RosePan is the game rebuilt as a real PC program, and 1.5 is a mod on top of it. The files it needs come from your own disc.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/divider-dark.svg">
  <img alt="" src="pictures/divider-light.svg" width="830">
</picture>

## How is it played?

With a controller or a keyboard, and always with your own original disc.

| | Controller | Keyboard |
|---|---|---|
| Run | left stick | WASD |
| Sprint | hold L3 | hold Shift |
| Change the view | Select + R3 | V |
| Strike | hold L2, R2 | hold F, Space |
| Step aside | Circle + stick | R + WASD |
| Push somebody away | Square | E |

The three views, and what else is new when she moves, stand under [Movement](docs/new/movement.md).

## What is the difference between RosePan and 1.5?

[RosePan](https://github.com/wagrenier/RosePan), by wagrenier, brings the game of 2006 to the PC. 1.5 changes how it plays: how Jennifer moves and fights, the cameras, the doors, saving and dying. It also opens rooms that stood shut, and puts new puzzles in them, so far in chapter 1. Without RosePan there would be no 1.5.

## Can I still play it as it was in 2006?

Yes. **What is new** on the start page switches each thing on or off, or all of them at once.

## Does it change the story?

No. What happens, what is said and how scenes are staged stays as it is. What we add lies beside the story, like the backyard with its puzzle and the hide and seek in chapter 1: you can go on without it.

## Which chapters work?

Chapters 1 to 5 are the ones we work on, and most of what is new is in chapter 1. You can start any chapter you have reached from the start page. If you get stuck, [tell us](https://github.com/Retr0Plus95/Rule-of-Rose-1.5/issues/new?template=fault.yml).

## Something is wrong. How do I tell you?

Press **F12** at that moment, or Select with R1 on a controller, and say in a few words what it was. Then open the Workshop (**F3**), **Saves**, **Something wrong?**. There you read exactly what we would get, and can change it. The button opens a form on GitHub with those words in it. Nothing is sent before you send it there.

## Does it send anything by itself?

At the start it asks GitHub one thing: the name of the newest version. Nothing about you or your PC is told. You can switch that off in the Workshop, under **Feel**.

## Where are my saves?

On Linux and the Steam Deck in `~/.local/share/Rule of Rose 1.5`, on Windows in `%APPDATA%\Rule of Rose 1.5`. In the Workshop, **Settings**, **Sound** has a button that opens the folder. A new version finds them again.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/divider-dark.svg">
  <img alt="" src="pictures/divider-light.svg" width="830">
</picture>

## Does it cost anything?

No, and we take no money for it. If you want to thank somebody, [thank wagrenier](https://github.com/sponsors/wagrenier).

## Where do I get the game?

We can't help with that. Please don't ask for files of the game here, and don't share links to them.

## Is it made with AI?

For the most part, yes. A person decides, plays and judges. Claude, an AI made by Anthropic, writes most of the code and drew the pictures on this page.

## Can I build it myself?

Not yet. You can read all of our own code, but our changes inside RosePan's files are missing here, and so are three small tables made from the game's data. [CONTRIBUTING.md](CONTRIBUTING.md) says more, and the [guide to the code](docs/code.md) shows what lies where.

## Can I help?

Yes, also without writing code: [CONTRIBUTING.md](CONTRIBUTING.md).
