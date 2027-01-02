import uuid
from contextlib import asynccontextmanager
from typing import Literal

import chess
from fastapi import FastAPI, HTTPException
from pydantic import BaseModel

from engine import Engine, EngineFailed

engine = Engine()
games = {}  # in memory for now; becomes Postgres on day 3


@asynccontextmanager
async def lifespan(app):
    await engine.start()
    yield
    engine.kill()


app = FastAPI(lifespan=lifespan)


class NewGame(BaseModel):
    color: Literal["white", "black"] = "white"
    level: Literal[1, 2, 3, 4] = 2


class PlayerMove(BaseModel):
    uci: str


def result(b):
    # Not result(claim_draw=True): that ends the game as soon as a player *could*
    # repeat a position, before the third repetition has happened.
    if b.result() == "*" and (b.is_repetition(3) or b.halfmove_clock >= 100):
        return "1/2-1/2"
    return b.result()


def view(gid):
    g = games[gid]
    b = g["board"]
    return {"id": gid, "fen": b.fen(), "moves": [m.uci() for m in b.move_stack],
            "turn": "white" if b.turn else "black", "color": g["color"],
            "level": g["level"], "result": result(b)}


def find(gid):
    if gid not in games:
        raise HTTPException(404, "game not found")
    return games[gid]


async def engine_turn(gid):
    g = games[gid]
    b = g["board"]
    if result(b) == "*":
        b.push(await engine.best_move(b.copy(), g["level"], gid))


@app.post("/games", status_code=201)
async def create(body: NewGame):
    gid = uuid.uuid4().hex
    games[gid] = {"board": chess.Board(), "color": body.color, "level": body.level}
    if body.color == "black":
        try:
            await engine_turn(gid)
        except EngineFailed:
            del games[gid]
            raise HTTPException(503, "engine unavailable, try again")
    return view(gid)


@app.get("/games/{gid}")
async def get(gid: str):
    find(gid)
    return view(gid)


@app.post("/games/{gid}/moves")
async def move(gid: str, body: PlayerMove):
    g = find(gid)
    b = g["board"]
    if result(b) != "*":
        raise HTTPException(409, "game is over")
    if b.turn != (g["color"] == "white"):
        raise HTTPException(409, "not your turn")
    try:
        m = chess.Move.from_uci(body.uci)
    except ValueError:
        raise HTTPException(422, "bad move format")
    if m not in b.legal_moves:
        raise HTTPException(422, "illegal move")
    b.push(m)
    try:
        await engine_turn(gid)
    except EngineFailed:
        b.pop()  # take the move back so the player can send it again
        raise HTTPException(503, "engine unavailable, try again")
    return view(gid)
