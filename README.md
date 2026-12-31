# Flowtunes

Endless music in the genre you pick, made on your own machine with Omarchy's local music model.

![Flowtunes playing a lo-fi tune, its shape drawn in dots over an aurora](docs/screenshot.png)

Pick a genre and the music never stops. The model makes one tune after another, each a little different from the last, and always has the next two ready behind the one playing, so a skip never waits. Lo-fi, Ambient, Synthwave, Deep House, Techno, Drum & Bass, Jazz, Classical, Downtempo, Post-Rock, Acoustic and Cinematic are there to flow to. Turn the lyrics on and the tunes are sung, with words the model writes in your language; leave them off for music alone.

Every tune has a name: a sung one is named for its hook, the line it sings most, and one nobody sings in gets two words of its genre, like Dusty Notebook or Neon Boulevard. The name is kept in the MP3's tag, and the tune in a folder of its genre in your music, like `~/Music/Deep House`, named for when it was made, its tempo and its key, and ending in `-instrumental` when nobody sings in it. A genre that has tunes from before plays those first, in a new order each time, before the model makes more, and any MP3 of your own in the folder plays along. The model runs in [omarchy-local-ai](https://github.com/omacom/omarchy-local-ai), and Flowtunes looks after it: it offers to set it up, saying how big a download it is and how much memory it needs, and starts it when you play. When there isn't room for it, Flowtunes says how much memory it needs and how much is free, names the other models holding the rest, and offers to stop the fewest of them that makes room. Press M to see the music model: whether it runs and how much memory it holds, an update when there is one, stop it to give its memory back, remove it to give its disk back, or pick another music model where this machine runs more than one.

## Shortcuts

| Keys | Action |
| --- | --- |
| Arrows | Move between the genres |
| Enter | Play the genre |
| Space | Pause or play |
| N | Skip to the next tune |
| L | Turn the lyrics on or off |
| M | Show the music model |
| G | Pick another genre |
| ? | All shortcuts |
| Q | Quit |

The media keys play, pause and skip too, as does anything else that speaks MPRIS, like `playerctl`, and the bar shows the tune that's playing. Previous starts the tune over.

## Command line

```sh
flowtunes            # pick a genre
flowtunes jazz       # start playing one right away
```

`flowtunes-make` makes new tunes with no window, for scripts and other music players. It saves them in the genre's folder like the app does, and prints the path of each one as it's saved:

```sh
flowtunes-make jazz             # make one tune
flowtunes-make jazz --count 3   # make three, one after another
flowtunes-make jazz --lyrics    # make one that's sung
flowtunes-make --check          # say whether the music model can make tunes now
flowtunes-make --genres         # list each genre's id, name and folder
```

It starts the music model when it's set up but stopped, and stops it again when it's done. Ctrl+C calls off the tune being made. It never sets up a model or stops another one to make room: it says what's in the way and ends with 3, and Flowtunes takes it from there. It ends with 1 when a tune couldn't be made, and with 2 when it's asked for something it doesn't know.

## License

MIT.
