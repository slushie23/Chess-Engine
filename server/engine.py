import asyncio, os
import chess, chess.engine

ENGINE_PATH = os.environ.get("ENGINE_PATH", "../build/chess")
LEVELS = {1: 1, 2: 2, 3: 4, 4: 6}  # level -> search depth


class EngineFailed(Exception):
    pass


class Engine:
    def __init__(self):
        self.proc = None
        self.lock = asyncio.Lock()  # one search at a time

    async def start(self):
        _, self.proc = await chess.engine.popen_uci(ENGINE_PATH)

    async def best_move(self, board, level, game_id, timeout=10):
        # A new game_id makes python-chess send "ucinewgame", which clears the engine's
        # memory. Without it, deep searches in one game would strengthen low levels in another.
        limit = chess.engine.Limit(depth=LEVELS[level])
        async with self.lock:
            for attempt in range(2):
                try:
                    if self.proc is None:
                        await self.start()
                    result = await asyncio.wait_for(self.proc.play(board, limit, game=game_id), timeout)
                    return result.move
                except (chess.engine.EngineError, asyncio.TimeoutError):
                    self.kill()  # crashed or hung: retry once on a fresh process
        raise EngineFailed

    def kill(self):
        if self.proc is not None:
            try:
                self.proc.transport.kill()
            except ProcessLookupError:
                pass
            self.proc = None
