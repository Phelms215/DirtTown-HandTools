// What lies in the barrows, kept beside the player's saves: one file for each save of the game. The file knows two states, the
// latest one and the one at the time of the game's own save. So a player who quits without saving finds the loads as that save has them.
#pragma once
#include "barrow.h"
#include <cstdint>
#include <string>
#include <vector>

namespace hand {
struct Kept { double at[3] = {}; double yaw = 0; bool held = false; Load load; };
// The game draws the limbs of a felled tree anew each time it comes into view, so which ones the saw took is ours to remember
struct Stripped { double foot[2] = {}; uint64_t gone = 0; bool stump = false; bool operator==(const Stripped&) const = default; };
struct Book { std::string stamp; std::vector<Kept> now, saved; std::vector<Stripped> trees, trees_saved; };  // stamp: which writing of the game's save `saved` goes with
std::string Print(const Book& b);
bool Read(const std::string& text, Book* out, std::string* why);

class Store {
public:
    // A map was opened. home: where our files are. save: the game's save it came from, "" for a new game. What lay in the barrows then
    std::vector<Kept> Open(const std::string& home, const std::string& map, const std::string& save);
    void Put(const std::vector<Kept>& now);                        // the latest, a few times a second. Written when it is another; a move alone can wait
    std::vector<Stripped> Trees() const { return book.trees; }     // as they were when the map was opened, or put since
    void PutTrees(const std::vector<Stripped>& now);
    void Look(const std::string& save);                            // about once a second: has the game been saved, or into another slot?
    void Again();                                                  // every few seconds: what could not be written is tried once more
    void Close();
    std::string trouble;                                           // what went wrong last, for the log. "" when nothing did
private:
    std::string NewFile() const, File() const;
    void Write();
    std::string home, map, save, stamp, left;                      // left: the new game's file, until the save has its own
    Book book;
    std::vector<Kept> written;                                     // what the file has as the latest
    int waited = 0;
    bool open = false, failed = false;
};
}
