#pragma once
#include <string>
#include <vector>
#include <map>
#include "../AtomNet/AtomNet_DatStruct.h"
namespace rg2 {
inline bool isHelpFlag(const std::string &word) {
    return word=="-h" || word=="-help" || word=="--help";
}
inline bool isAtomEditHelp(const std::vector<std::string> &words) {
    return words.size()==2 && isHelpFlag(words[1]) &&
           (words[0]=="addb" || words[0]=="addtobond" || words[0]=="elesub");
}
// Optional cooperative UI callback; null for CLI/API.
extern void (*uiPoll)();
void pollUi();
struct Step {
    std::string command, source, stage;
    int line=0;
    unsigned long calls=0, passed=0, rejected=0, errors=0;
    double seconds=0;
};
struct Workflow {
    bool enabled=false, strict=false, trace=false;
    std::vector<Step> init, search, finalize;
};
Workflow &workflow();
void resetWorkflow();
std::string trim(std::string text);
std::string firstWord(const std::string &text);
std::vector<std::string> splitCommands(const std::string &line);
std::vector<std::string> tokens(const std::string &line);
int loadWorkflow(const std::string &filename, bool strict=true);
int validateCommands(const std::string &text, std::string &why, bool inWorkflow=false);
int validateWorkflow();
int runPhase(std::vector<Step> &steps, AN_NET *net, bool searchPhase);
int runCommands(AN_NET *net, const std::string &commands);
int acceptCandidate(AN_NET *net);
void printPlan();
void writeReport(const std::string &path, int exitCode, const std::string &config, unsigned seed);
int readSettings(const char *path);
int applySetting(const std::string &line, const std::string &source, int number, bool execute=true);
int validateSettings(bool search);
std::string expandCommandTypes(const std::string &command);
const std::vector<std::string> &resolvedSettings();
}
