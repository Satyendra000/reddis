#include <bits/stdc++.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <thread>
#include <mutex>
#include <fstream>
#include <chrono>

using namespace std;
#define ll long long

struct Node {
    string key;
    string value;
    long long expiry_time; 
    Node(string k, string v, ll t) : key(k), value(v), expiry_time(t) {}
};

unordered_map<string, list<Node>::iterator> database;
list<Node> listt;
ll maxCap = 5; 
mutex db_mutex;
string AOF_FILE = "database.aof";

long long get_now() {
    return chrono::duration_cast<chrono::seconds>(chrono::system_clock::now().time_since_epoch()).count();
}

void appendData(const string & command) {
    ofstream file(AOF_FILE, ios::app);
    if(file.is_open()) {
        file << command << "\n";
        file.close();
    }
}

void evict_if_needed() {
    if (listt.size() > maxCap) {
        string oldest_key = listt.back().key;
        cout << "LRU Limit Reached! Evicting: " << oldest_key << "\n";
        database.erase(oldest_key); 
        listt.pop_back();           
    }
}

void loadData() {
    ifstream file(AOF_FILE);
    if(!file.is_open()) return;

    string line;
    int cnt = 0;
    while(getline(file, line)) {
        istringstream iss(line);
        vector<string> args;
        string word;
        while(iss >> word) args.push_back(word);
        
        if(args.size() >= 3 && args[0] == "SET") {
            listt.push_front(Node(args[1], args[2], 0));
            database[args[1]] = listt.begin();
            evict_if_needed();
            cnt++;
        } else if (args.size() >= 2 && args[0] == "DEL") {
            if (database.find(args[1]) != database.end()) {
                listt.erase(database[args[1]]); 
                database.erase(args[1]);        
                cnt--; 
            }
        }
    }
    cout << "Recovered " << cnt << " keys from disk \n";
}

void garbage_collector() {
    while(true) {
        this_thread::sleep_for(chrono::seconds(1)); 
        
        lock_guard<mutex> lock(db_mutex);
        long long now = get_now();
        
        for (auto it = database.begin(); it != database.end(); ) {
            if (it->second->expiry_time > 0 && now > it->second->expiry_time) {
                cout << "Garbage Collector erased expired key: " << it->first << "\n";
                listt.erase(it->second); 
                it = database.erase(it); 
            } else {
                ++it;
            }
        }
    }
}

void client_helper(int client_socket) {
   char buffer[1024];
    while (true) {
        memset(buffer, 0, sizeof(buffer)); 
        int bytes_read = read(client_socket, buffer, sizeof(buffer) - 1);
        if (bytes_read <= 0) break; 

        string command(buffer);
        istringstream iss(command);
        vector<string> args;
        string word;
        while (iss >> word) args.push_back(word);
        if (args.empty()) continue;

        string response;
        long long now = get_now();

        if (args[0] == "SET" && args.size() >= 3) {
            lock_guard<mutex> lock(db_mutex); 
            
            if (database.find(args[1]) != database.end()) {
                auto it = database[args[1]];
                it->value = args[2];
                it->expiry_time = 0;
                listt.splice(listt.begin(), listt, it); 
            } else {
                listt.push_front(Node(args[1], args[2], 0));
                database[args[1]] = listt.begin();
                evict_if_needed(); 
            }

            appendData(args[0] + " " + args[1] + " " + args[2]); 
            response = "+OK\n";
        } 
        else if (args[0] == "SETEX" && args.size() >= 4) {
            lock_guard<mutex> lock(db_mutex);
            long long duration = stoll(args[2]);
            
            if (database.find(args[1]) != database.end()) {
                auto it = database[args[1]];
                it->value = args[3]; 
                it->expiry_time = now + duration;
                listt.splice(listt.begin(), listt, it);
            } else {
                listt.push_front(Node(args[1], args[3], now + duration));
                database[args[1]] = listt.begin();
                evict_if_needed();
            }
            response = "+OK\n";
        }
        else if (args[0] == "GET" && args.size() >= 2) {
            lock_guard<mutex> lock(db_mutex); 
            auto it = database.find(args[1]);
            
            if (it != database.end()) {
                if (it->second->expiry_time > 0 && now > it->second->expiry_time) {
                    listt.erase(it->second);
                    database.erase(it);
                    response = "(nil)\n";
                } else {
                    listt.splice(listt.begin(), listt, it->second);
                    response = it->second->value + "\n"; 
                }
            } else {
                response = "(nil)\n"; 
            }
        } 
        else if (args[0] == "DEL" && args.size() >= 2) {
            lock_guard<mutex> lock(db_mutex); 
            auto it = database.find(args[1]);
            if (it != database.end()) {
                listt.erase(it->second); 
                database.erase(it);      
                appendData(args[0] + " " + args[1]); 
            }
            response = "+OK\n";
        } 
        else {
            response = "-ERR Unknown Command\n";
        }

        send(client_socket, response.c_str(), response.length(), 0);
    }
    close(client_socket);
}

int main() {
    loadData(); 

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(6379);

    bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr));
    listen(server_fd, 5);

    cout << "🚀 Redis Engine (LRU + TTL) started! Listening on port 6379...\n";

    thread gc_thread(garbage_collector);
    gc_thread.detach();

    while(true) {
        int client_socket = accept(server_fd, nullptr, nullptr);
        if(client_socket < 0) continue;
        thread client_thread(client_helper, client_socket);
        client_thread.detach();
    }

    close(server_fd);
    return 0;
}