# Flowtunes

Endless music in the genre you pick, made with a music model on your computer or a server over LAN or Tailscale.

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
| Ctrl+R | Connect a music server |
| G | Pick another genre |
| ? | All shortcuts |
| Q | Quit |

The media keys play, pause and skip too, as does anything else that speaks MPRIS, like `playerctl`, and the bar shows the tune that's playing. Previous starts the tune over.

## Remote music models

Press **Ctrl+R**, or choose **Connect a music server**, to use a DGX Spark or another machine. Enter its HTTP or HTTPS URL, an optional local file containing its API key, and its server type: ACE-Step (`ace-server` or `audio.cpp`, vocals and instrumental) or Stable Audio (`sa3-server`, instrumental). For `audio.cpp`, also enter the configured model ID. **Use and test server** saves the connection and checks model discovery. A gateway URL can include a route such as `/music` or `/local-ai/ace-step`; a trailing `/v1` is accepted too.

Direct connections work without installing a local model engine. The chosen server stays selected across restarts; an unavailable remote reports an error and never falls back to a model on this machine. Generated MP3s are saved locally as before. Use **Use Omarchy model discovery** to return to the existing local and paired-tailnet model picker.

See [Remote model setup](docs/remote-models.md) for the required model files, DGX setup, gateway routing, and compatibility checks. Text models served by LM Studio or Ollama do not provide the music-generation API Flowtunes requires.

## Command line

```sh
flowtunes            # pick a genre
flowtunes jazz       # start playing one right away
```

## License

MIT.
