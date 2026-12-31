# Deploying

`deploy.sh` copies the committed code to a server over SSH, and builds and runs it there with
Docker Compose. Caddy, in a container of its own, serves the page's files on port 8474 and passes
`/api/` requests on to `sg serve`, which isn't published:

```bash
./deploy.sh debian@203.0.113.7
```

The server needs Docker, with Compose. The UI answers anyone who can reach the port, and it reads
the graph, so there's nothing to change through it. A query stops at [a limit of memory and
time](ui.md#the-ui), and the server runs eight at once, which take about 1 GB together when they're all heavy.
