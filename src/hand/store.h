// What lies in the barrows, kept beside the player's saves: one file for each save of the game, and what went with older ones. The file knows two states, the
// latest one and the one at the time of the game's own save. So a player who quits without saving finds the loads as that save has them.
#pragma once
#include "barrow.h"
#include "rest.h"
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace hand {
struct Kept { double at[3] = {}; double yaw = 0; bool held = false; Load load; };
// The game draws the limbs of a felled tree anew each time it comes into view, so which ones the saw took is ours to remember
struct Stripped { double foot[2] = {}; uint64_t gone = 0; bool stump = false; bool operator==(const Stripped&) const = default; };
struct Stored { std::string tool; int count = 0; bool operator==(const Stored&) const = default; };      // put away by the player: its id, in the order they went in
struct Book { std::string stamp; std::vector<Kept> now, saved; std::vector<Stripped> trees, trees_saved; std::vector<Stored> stored, stored_saved; Rest rest, rest_saved; double format = 1; Table top; };  // stamp: which writing of the game's save `saved` goes with. rest and below: what a newer version of ours wrote, which stays as it is
std::string Print(const Book& b);
bool Read(const std::string& text, Book* out, std::string* why);

class Store {
public:
    using Job = std::function<void()>;
    std::function<void(Job)> later = [](Job job) { job(); };       // the game gives these to another thread, one after the other
    std::function<void()> wait = [] {};                            // until all of them are done
    int quiet = 2;                                                 // seconds the game's save has to lie still before we read it
    // A map was opened. home: where our files are. save: the game's save it came from, "" for a new game. What lay in the barrows then
    std::vector<Kept> Open(const std::string& home, const std::string& map, const std::string& save);
    void Put(const std::vector<Kept>& now);                        // the latest, a few times a second. Written when it is another; a move alone can wait
    std::vector<Stripped> Trees() const { return book.trees; }     // as they were when the map was opened, or put since
    void PutTrees(const std::vector<Stripped>& now);
    std::vector<Stored> Away() const { return pocket.stored; }     // what is put away. It is the player's, on every map and in every save: see Pocket
    void PutAway(const std::vector<Stored>& now);
    void Look(const std::string& save);                            // about once a second: has the game been saved, or into another slot?
    void Again();                                                  // every few seconds: what could not be written is tried once more
    void Close();
    std::string trouble;                                           // what went wrong last, for the log. "" when nothing did
    std::string note;                                              // what else the log should say
private:
    std::string NewFile() const, File() const;
    void Write();
    // What the player has on them has a file of its own. It counts from the game's next save on, whichever that is: who quits without saving has put nothing away
    // and taken nothing out. Its stamp is that of the newest of all saves
    void OpenPocket(), TakeOver(), WritePocket(); std::string Newest() const;
    Book pocket;
    void Hear(), Older(), Now(bool fresh);
    struct Due { std::string save, stamp; std::shared_ptr<const Book> book; bool fresh = false; } due;
    std::string home, map, save, stamp, left;                      // left: the new game's file, until the save has its own
    Book book;
    std::vector<Kept> written;                                     // what the file has as the latest
    int waited = 0;
    bool open = false; std::shared_ptr<std::atomic<bool>> failed = std::make_shared<std::atomic<bool>>(false); std::shared_ptr<std::atomic<bool>> pocket_failed = std::make_shared<std::atomic<bool>>(false);      // the last writing. Set where it is written
};
}
