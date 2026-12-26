# Remote music models

Flowtunes is a Qt Quick desktop music player. `Models` discovers and manages Omarchy models, `Flow` composes and queues songs, and `Mpris` exposes playback to the desktop. MP3 playback and storage always happen on the desktop; generation can happen anywhere the desktop can reach over HTTP or HTTPS.

There are two connection paths:

- **Omarchy discovery:** reads `status.json`, `list.json`, and paired music models in `network.json`. Credentials for a paired host come from Omarchy's `agent-local/remotes/<host>.key` file.
- **Direct server:** press **Ctrl+R** and save a URL, server type, and optional key-file path. This path needs no local engine, GPU, or model download. An explicit remote selection takes precedence over discovery and never falls back to local generation.

## What to download

There are two ACE-Step packaging formats with different runtimes and HTTP APIs:

- **audio.cpp:** a single GGUF can bundle the planner, text encoder, diffusion transformer, VAE, and model specification. Select **ACE-Step (audio.cpp)** in Flowtunes and enter the configured server model ID. Flowtunes calls `/v1/tasks/run`, receives WAV audio, and encodes it locally as MP3 with FFmpeg.
- **ace-server:** separate GGUF files for the four stages, with `/lm`, `/synth`, and asynchronous `/job` endpoints. Select **ACE-Step (ace-server)**.

`WaveCut/minimax-music3-turbo8-audiocpp-artifacts-private` contains `acestep/ace-step-1.5-xl-turbo-q8_0.gguf`. Its GGUF header declares `general.architecture = audiocpp`, family `ace_step`, and a bundled XL Turbo pipeline. It includes all four stages; no companion weights are needed for that package. The repository name does not mean this file is a MiniMax checkpoint. This package has been loaded and used for a non-silent, stereo 48 kHz generation on a GB10 using the pinned runtime below.

Do not substitute an `audiocpp` GGUF into `ace-server`. Omarchy's pinned `ace-server` recognizes `acestep-lm`, `acestep-dit`, `acestep-text-enc`, and `acestep-vae`. These are distinct packaging formats.

### Separate files for ace-server

The baseline supported by Omarchy's music catalog is **ACE-Step 1.5 Turbo** on `acestep.cpp`'s **ace-server**. Its four companion files are available from [Serveurperso/ACE-Step-1.5-GGUF](https://huggingface.co/Serveurperso/ACE-Step-1.5-GGUF/tree/main):

| Stage | File |
| --- | --- |
| Song structure, lyrics, and audio codes | `acestep-5Hz-lm-4B-Q8_0.gguf` |
| Diffusion transformer | `acestep-v15-turbo-Q8_0.gguf` |
| Text embedding | `Qwen3-Embedding-0.6B-Q8_0.gguf` |
| Audio decoder | `vae-BF16.gguf` |

Omarchy's [ARM CUDA recipe](https://github.com/omacom/omarchy-local-ai/blob/master/recipes/ace-step-1.5-turbo-acestep-cuda.toml) pins these at revision `666ac70204440867d8c01ba4b119cc79c95b370a`: about **7.57 GiB** of weights, plus the server runtime. Download only the required files, rather than the entire repository.

For **XL Turbo**, the same repository offers `acestep-v15-xl-turbo-Q8_0.gguf` as the diffusion stage. Keep the other three companion files. XL needs a runtime that supports that checkpoint; validate the complete pipeline with a generated song before relying on it. The baseline recipe's memory and timing measurements do not apply to XL.

## Run the server on a DGX Spark or GB10 workstation

### audio.cpp with an existing single-file package

These scripts run **on the Spark**, from a checkout of this fork. They build [audio.cpp](https://github.com/0xShug0/audio.cpp) at revision `6f2aa494b0a129401d0b853b51b318d697c8e9b3`, selecting ACE-Step and CUDA architecture 121. They use the host's installed CUDA toolkit, CMake, Git, Python, and compiler rather than changing system packages. The default toolkit path is `/usr/local/cuda`; set `FLOWTUNES_CUDA_ROOT` for another location.

```sh
bin/build-audiocpp-spark
bin/validate-audiocpp-spark /absolute/path/to/ace-step-1.5-xl-turbo-q8_0.gguf
bin/serve-audiocpp-spark /absolute/path/to/ace-step-1.5-xl-turbo-q8_0.gguf
bin/share-audiocpp-spark svc:your-existing-gateway
```

The validation command makes a ten-second instrumental sample and checks its WAV format, duration, and non-silent PCM. The server command installs a dedicated `flowtunes-music.service` user unit and registers model ID **`ace-xl`**, with lazy loading and a loopback listener at **`127.0.0.1:8086`**. Source, build, configuration, logs, and validation samples live under `~/.local/share/flowtunes/audiocpp`. Set `FLOWTUNES_RUNTIME_ROOT` to the same absolute directory for the build, validation, and service commands to use another location. Existing conflicting configuration is refused.

The sharing command adds **`/music`** to an existing Tailscale HTTPS service. It snapshots Serve configuration and verifies existing routes after the addition. In Flowtunes, use:

```text
URL:        https://<gateway>.ts.net/music
Server:     ACE-Step (audio.cpp)
Model ID:   ace-xl
Key file:   empty for this deployment
```

This deployment uses Tailscale's access policy; it does not add bearer authentication to the native server. The listener stays on loopback. A separate authenticated reverse proxy can enforce bearer tokens for other deployments.

The connection test checks `/v1/models` for the selected ID with `family: ace_step`, `task: gen`, and `mode: offline`. Registration can succeed before weights are loaded; playing a genre verifies the real generation path. The Tailscale route must carry `/health`, `/v1/models`, and `/v1/tasks/run`, and permit long synchronous generation requests.

To stop generation and release the dedicated server's memory, run `systemctl --user stop flowtunes-music.service`. To prevent it starting at login, run `systemctl --user disable flowtunes-music.service`. The sharing command only adds a route; it does not stop the original gateway.

### ace-server with separate model files

Place the four compatible GGUF files together in one model directory on the server. `ace-server` scans that directory directly, rather than recursively. Keep a single diffusion model there if you want deterministic default selection; Flowtunes currently uses the server's default model in each stage.

Omarchy ships an [ARM CUDA runtime](https://github.com/omacom/omarchy-local-ai/blob/master/runtimes/acestep-cuda.toml) built for GB10-class GPUs. Its [container build](https://github.com/omacom/omarchy-local-ai/blob/master/images/acestep-cuda/Containerfile) pins the source, CUDA version, and authentication patches. Match the runtime's CUDA requirements to the host driver before deploying it. On an Omarchy server, use the engine's supported model setup and sharing workflow. A Spark running another Linux distribution needs an independently deployed music server.

The authenticated Omarchy build accepts this command (adjust paths to the server's files):

```sh
ace-server --models /srv/models/acestep \
  --host 127.0.0.1 --port 8085 \
  --api-key-file /srv/secrets/flowtunes.key
```

Binding to loopback works with a gateway on the same host. For a direct LAN connection, bind to the server's LAN address instead and use that address in Flowtunes. CUDA execution requires a CUDA build of the server and, for containers, working NVIDIA GPU access.

## Route the music API through Tailscale

Keep your existing text-model routes. Add a separate music route, for example:

```text
https://<gateway>.ts.net/local-ai/music/*
    -> http://127.0.0.1:8085/*
```

The proxy must strip `/local-ai/music` before forwarding and preserve HTTP methods, query strings, bearer authorization, JSON bodies, and binary multipart responses. Give the initial job submission enough time to be accepted; synthesis runs asynchronously and is polled separately.

Flowtunes needs the following routes under the same base URL:

| Route | Use |
| --- | --- |
| `GET /props` | Check available music-model stages |
| `POST /lm` | Write a song with ACE-Step |
| `POST /synth` | Synthesize audio |
| `GET /job?id=…` | Poll a job |
| `GET /job?id=…&result=1` | Download its result |
| `POST /job?id=…&cancel=1` | Cancel unused work |

A gateway advertising only `/v1/models` and chat completions cannot serve these requests. An OpenAI-compatible text model in LM Studio is not a substitute for `ace-server`.

In Flowtunes, enter the routed base URL, select **ACE-Step**, and choose **Use and test server**. `/props` must return a `models` object with nonempty `lm`, `embedding`, `dit`, and `vae` arrays. Stable Audio's `sa3-server` instead needs `dit`, `decoder`, `text_encoder`, and `tokenizer` arrays and generates instrumental tracks directly through `/synth`.

Put the server's bearer token in a readable local file and enter its absolute path or a `~/` path. Flowtunes saves the path, not the token, in its settings. HTTPS uses normal certificate verification. Redirects are refused, so enter the final URL rather than a redirecting alias.

The connection test checks authentication and model discovery; playing a genre verifies synthesis and MP3 delivery. If the test succeeds but playback fails, check the server's generation logs and the gateway's synthesis and job routes.

## Failure and switching behavior

Generation stages have a 15-minute deadline. Connection failures are retried using the existing playback queue behavior, and saved tracks remain on the desktop. Changing servers keeps the currently playing track and refreshes the pending queue. With ace-server and sa3-server, jobs and cancellations retain the original URL and token, including jobs acknowledged after the switch. With audio.cpp, switching or stopping closes the synchronous request and drops its result; backend inference may still finish because this API has no job-cancellation endpoint. Audio.cpp tracks receive genre-based titles because the combined response does not provide ace-server's separate lyric-writing result. Remote selection does not start, stop, install, or remove models on the desktop.

## Development checks

Run `bin/test` to build and execute the Qt tests offscreen. The suite uses temporary settings and fake HTTP servers to cover generation through gateway paths, credentials, server validation, redirects, job deadlines, and late cancellation during server changes. It also opens the real QML server settings window. These checks do not establish compatibility with an untested checkpoint or a particular live GPU deployment.
