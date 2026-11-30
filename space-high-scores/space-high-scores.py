import zmq
import space_high_scores_pb2
import curses
from typing import Dict

class ScoreDisplay:
    def __init__(self):
        self.context = zmq.Context()
        self.socket = self.context.socket(zmq.SUB)
        self.socket.connect("tcp://localhost:5559")
        self.socket.setsockopt_string(zmq.SUBSCRIBE, "")
        self.scores: Dict[str, int] = {}
        self.current_players = set()

    def run(self, stdscr):
        curses.curs_set(0)
        while True:
            message = self.socket.recv()
            score_update = space_high_scores_pb2.ScoreUpdate()
            score_update.ParseFromString(message)
            
            # Get set of players in current update
            new_players = {player.id for player in score_update.scores}
            
            # Remove disconnected players
            disconnected = self.current_players - new_players
            for player_id in disconnected:
                self.scores.pop(player_id, None)
            
            # Update current players set
            self.current_players = new_players
            
            # Update scores
            for player in score_update.scores:
                self.scores[player.id] = player.score
            
            # Display scores
            stdscr.clear()
            stdscr.addstr(0, 0, "HIGH SCORES")
            sorted_scores = sorted(self.scores.items(), key=lambda x: x[1], reverse=True)
            for i, (player_id, score) in enumerate(sorted_scores):
                stdscr.addstr(i + 2, 0, f"{player_id}: {score}")
            stdscr.refresh()

if __name__ == "__main__":
    display = ScoreDisplay()
    curses.wrapper(display.run)