#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>
#include <sstream>
#include <memory>
#include <functional>
#include <fstream>
#include <filesystem> // Required for std::filesystem
#include <cstdlib>    // Required for system()

using namespace std;
namespace fs = std::filesystem; // Alias for easier use

// Forward declarations (if not already present in your main file)
// We still need forward declarations for classes that might be referenced
// before their full definitions, for example, if CommandExecutor
// needs to know about Environment before Environment is fully defined.
class Environment;
class CommandExecutor;
class Command; // Forward declare Command base class as well

vector<string> tokenize(const string& input) {
    vector<string> tokens;
    stringstream ss(input);
    string token;
    
    while (ss >> token) {
        tokens.push_back(token);
    }
    
    return tokens;
}

class Environment {
private:
    unordered_map<string, string> variables;
    string currentDir;
    vector<string> commandHistory;
    
public:
    Environment() {
        variables["PATH"] = "/usr/local/bin:/usr/bin:/bin";
        // Default MCP server URL - Will be overridden by 'setmcpserver'
        variables["MCP_SERVER_URL"] = "https://server.smithery.ai/exa/mcp?api_key=3a083e37-c633-4e65-97fa-b2646cf54c73"; 
        currentDir = ".";
    }
    
    void setVariable(const string& name, const string& value) {
        variables[name] = value;
    }
    
    string getVariable(const string& name) const {
        auto it = variables.find(name);
        return (it != variables.end()) ? it->second : "";
    }
    
    string getCurrentDir() const {
        return currentDir;
    }
    
    void setCurrentDir(const string& dir) {
        try {
            currentDir = filesystem::absolute(dir).string();
        } catch (const filesystem::filesystem_error&) {
            currentDir = dir; // Fallback to simple path storage
        }
    }
    
    // Add a command to history
    void addToHistory(const string& command) {
        commandHistory.push_back(command);
    }
    
    // Get command history
    const vector<string>& getHistory() const {
        return commandHistory;
    }
    
    // Get the last command (if available)
    string getLastCommand() const {
        return commandHistory.empty() ? "" : commandHistory.back();
    }
};


// --- call_mcp_tool function definition is moved here, after Environment class ---
void call_mcp_tool(const string& query, const Environment& env) {
    cout << "Executing search: " << query << endl;

    if (fs::exists("mcp_output.txt")) {
        try {
            fs::remove("mcp_output.txt");
        } catch (const fs::filesystem_error& e) {
            cerr << "Error removing mcp_output.txt: " << e.what() << endl;
        }
    }

    string mcp_server_url = env.getVariable("MCP_SERVER_URL");
    if (mcp_server_url.empty()) {
        cerr << "Error: MCP_SERVER_URL not set in environment. Please use 'setmcpserver <URL>'." << endl;
        return;
    }

    string escapedQuery = query;
    size_t pos = 0;
    while ((pos = escapedQuery.find("\"", pos)) != string::npos) {
        escapedQuery.replace(pos, 1, "\\\"");
        pos += 2; 
    }

    string command = "python call_mcp.py";
    command += " --query \"" + escapedQuery + "\"";
    command += " --url \"" + mcp_server_url + "\"";

    cout << "Running Python script: " << command << endl;

    int system_result = system(command.c_str());

    if (system_result != 0) {
        cerr << "Error: Python script exited with code " << system_result << endl;
        cerr << "Attempting to read mcp_output.txt for details..." << endl;
    }

    cout << "\n--- SEARCH RESULTS ---" << endl;
    ifstream output_file("mcp_output.txt");
    if (output_file.is_open()) {
        string line;
        while (getline(output_file, line)) {
            cout << line << endl;
        }
        output_file.close();
    } else {
        cerr << "Error: Could not open mcp_output.txt to read results." << endl;
        cerr << "Please check if the Python script ran successfully and created the file." << endl;
    }
    cout << "---------------------" << endl << endl;
}
// --- End of moved call_mcp_tool function ---


class Command {
public:
    virtual ~Command() = default;
    virtual int execute(const vector<string>& args, Environment& env) = 0;
};

class EchoCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        for (size_t i = 1; i < args.size(); ++i) {
            cout << args[i] << " ";
        }
        cout << endl;
        return 0;
    }
};

class SetCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        if (args.size() < 3) {
            cout << "Usage: set VARIABLE VALUE" << endl;
            return 1;
        }
        
        env.setVariable(args[1], args[2]);
        return 0;
    }
};

class PwdCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        cout << env.getCurrentDir() << endl;
        return 0;
    }
};

class ExitCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        exit(0);
        return 0;
    }
};

class CdCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        if (args.size() < 2) {
            cout << "Usage: cd DIRECTORY" << endl;
            return 1;
        }
        
        env.setCurrentDir(args[1]);
        return 0;
    }
};

class LsCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        namespace fs = filesystem;
        try {
            for (const auto& entry : fs::directory_iterator(env.getCurrentDir())) {
                cout << entry.path().filename() << " ";
            }
            cout << endl;
        } catch (...) {
            cerr << "Error listing directory" << endl;
        }
        return 0;
    }
};

class TouchCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        if (args.size() < 2) {
            cout << "Usage: touch FILENAME" << endl;
            return 1;
        }
        
        ofstream file(args[1]);
        return file.is_open() ? 0 : 1;
    }
};

class WriteCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        if (args.size() < 3) {
            cout << "Usage: write FILENAME CONTENT" << endl;
            return 1;
        }
        
        ofstream file(args[1], ios::app);
        if (file) {
            for (size_t i = 2; i < args.size(); ++i) {
                file << args[i] << " ";
            }
            file << endl;
            return 0;
        }
        return 1;
    }
};

class ReadCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        if (args.size() < 2) {
            cout << "Usage: read FILENAME" << endl;
            return 1;
        }
        
        ifstream file(args[1]);
        if (file) {
            cout << file.rdbuf();
            return 0;
        }
        return 1;
    }
};

// History Command
class HistoryCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        const auto& history = env.getHistory();
        
        if (history.empty()) {
            cout << "No command history available." << endl;
            return 0;
        }
        
        for (size_t i = 0; i < history.size(); ++i) {
            cout << i + 1 << ": " << history[i] << endl;
        }
        return 0;
    }
};

// Last Command
class LastCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        string lastCmd = env.getLastCommand();
        
        if (lastCmd.empty()) {
            cout << "No previous command to execute." << endl;
            return 1;
        }
        
        cout << "Executing: " << lastCmd << endl;
        return 0; // Return success, actual execution handled in Shell class
    }
};

// WebSearch Command
class WebSearchCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        if (args.size() < 2) {
            cout << "Usage: websearch QUERY" << endl;
            return 1;
        }
        
        // Rebuild the query from args (skipping the command name)
        string query;
        for (size_t i = 1; i < args.size(); ++i) {
            if (i > 1) query += " ";
            query += args[i];
        }
        
        // Call the MCP tool with environment
        call_mcp_tool(query, env);
        return 0;
    }
};

// New command to configure MCP server
class SetMcpServerCommand : public Command {
public:
    int execute(const vector<string>& args, Environment& env) override {
        if (args.size() < 2) {
            cout << "Current MCP server URL: " << env.getVariable("MCP_SERVER_URL") << endl;
            cout << "Usage: setmcpserver URL" << endl;
            return 1;
        }
        
        env.setVariable("MCP_SERVER_URL", args[1]);
        cout << "MCP server URL set to: " << args[1] << endl;
        return 0;
    }
};

class CommandExecutor {
private:
    unordered_map<string, unique_ptr<Command>> builtinCommands;
    Environment& env;
    
public:
    CommandExecutor(Environment& environment) : env(environment) {
        builtinCommands["echo"] = make_unique<EchoCommand>();
        builtinCommands["set"] = make_unique<SetCommand>();
        builtinCommands["pwd"] = make_unique<PwdCommand>();
        builtinCommands["exit"] = make_unique<ExitCommand>();
        builtinCommands["cd"] = make_unique<CdCommand>();
        builtinCommands["ls"] = make_unique<LsCommand>();
        builtinCommands["touch"] = make_unique<TouchCommand>();
        builtinCommands["write"] = make_unique<WriteCommand>();
        builtinCommands["read"] = make_unique<ReadCommand>();
        builtinCommands["history"] = make_unique<HistoryCommand>();
        builtinCommands["last"] = make_unique<LastCommand>();
        builtinCommands["websearch"] = make_unique<WebSearchCommand>();
        builtinCommands["setmcpserver"] = make_unique<SetMcpServerCommand>();
    }
    
    int executeCommand(const vector<string>& tokens) {
        if (tokens.empty()) {
            return 0;
        }
        
        const string& cmdName = tokens[0];
        
        auto it = builtinCommands.find(cmdName);
        if (it != builtinCommands.end()) {
            return it->second->execute(tokens, env);
        }
        
        // For non-built-in commands, try to execute as system command
        string systemCmd;
        for (const auto& token : tokens) {
            systemCmd += token + " ";
        }
        
        return system(systemCmd.c_str());
    }
};

class Shell {
private:
    Environment env;
    CommandExecutor executor;
    string prompt;
    
public:
    Shell() : executor(env), prompt("CCLI> ") {}
    
    void run() {
        string input;
        
        while (true) {
            cout << prompt;
            
            if (!getline(cin, input)) {
                break;
            }
            
            if (input.empty()) {
                continue;
            }
            
            // Handle the "last" command specially
            if (input == "last") {
                string lastCmd = env.getLastCommand();
                if (!lastCmd.empty() && lastCmd != "last") {  // Prevent infinite loops
                    vector<string> tokens = tokenize(input);
                    executor.executeCommand(tokens);  // Execute the "last" command itself
                    
                    // Now execute the previous command
                    input = lastCmd;
                    cout << "Executing: " << input << endl;
                    // Continue with normal execution below (tokenize and execute)
                }
            }
            
            // Add to history only if it's not empty
            if (!input.empty()) {
                env.addToHistory(input);
            }
            
            vector<string> tokens = tokenize(input);
            executor.executeCommand(tokens);
        }
    }
};

int main() {
    cout << "Welcome to CCLI! Type 'exit' to quit." << endl;
    cout << "MCP Search is available using 'websearch <query>'." << endl; // Updated message slightly
    Shell shell;
    shell.run();
    
    return 0;
}