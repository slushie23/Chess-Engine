import random
import chess, httpx

api = httpx.Client(base_url="http://127.0.0.1:8000", timeout=30)

for color in ("white", "black"):
    g = api.post("/games", json={"color": color, "level": 2}).json()
    url = f"/games/{g['id']}/moves"
    for bad in ("e2e5", "zz", ""):
        assert api.post(url, json={"uci": bad}).status_code == 422
    while g["result"] == "*":
        legal = list(chess.Board(g["fen"]).legal_moves)
        r = api.post(url, json={"uci": random.choice(legal).uci()})
        r.raise_for_status()
        g = r.json()
    assert api.post(url, json={"uci": "e2e4"}).status_code == 409
    print(color, g["result"], len(g["moves"]), "plies")
assert api.get("/games/nope").status_code == 404
print("all good")
