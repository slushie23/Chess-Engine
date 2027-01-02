# Checks draws, level mixing and engine failure. Needs the engine, but not a running API.
import asyncio
import chess, httpx
import main
from engine import Engine, EngineFailed


def test_draws():
    b = chess.Board()
    shuffle = "g1f3 g8f6 f3g1 f6g8 g1f3 g8f6 f3g1 f6g8".split()
    for uci in shuffle:
        assert main.result(b) == "*"  # still going until the third repetition
        b.push_uci(uci)
    assert main.result(b) == "1/2-1/2"

    assert main.result(chess.Board("7k/8/8/8/8/8/8/R6K w - - 99 80")) == "*"
    assert main.result(chess.Board("7k/8/8/8/8/8/8/R6K w - - 100 80")) == "1/2-1/2"
    # Checkmate on the 100th half-move is still a win
    assert main.result(chess.Board("R5k1/5ppp/8/8/8/8/8/7K b - - 100 80")) == "1-0"


async def test_levels_do_not_mix():
    fresh, shared = Engine(), Engine()
    b = chess.Board()
    for i, uci in enumerate("e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 d2d3 f8c5 c2c3 d7d6".split()):
        b.push_uci(uci)
        expected = await fresh.best_move(b.copy(), 1, f"fresh{i}")
        await shared.best_move(b.copy(), 4, f"deep{i}")
        assert await shared.best_move(b.copy(), 1, f"shallow{i}") == expected
    fresh.kill()
    shared.kill()


async def test_engine_failure():
    async def fail(*args):
        raise EngineFailed

    working = main.engine.best_move
    transport = httpx.ASGITransport(app=main.app)
    async with httpx.AsyncClient(transport=transport, base_url="http://test", timeout=30) as api:
        game = (await api.post("/games", json={})).json()
        url = f"/games/{game['id']}"

        main.engine.best_move = fail
        assert (await api.post(url + "/moves", json={"uci": "e2e4"})).status_code == 503
        assert (await api.get(url)).json()["moves"] == []
        before = len(main.games)
        assert (await api.post("/games", json={"color": "black"})).status_code == 503
        assert len(main.games) == before

        main.engine.best_move = working
        r = await api.post(url + "/moves", json={"uci": "e2e4"})
        assert r.status_code == 200 and len(r.json()["moves"]) == 2
    main.engine.kill()


async def run():
    test_draws()
    await test_levels_do_not_mix()
    await test_engine_failure()
    await asyncio.sleep(0.2)  # let killed engines close, or Windows prints warnings on exit
    print("all good")

asyncio.run(run())
