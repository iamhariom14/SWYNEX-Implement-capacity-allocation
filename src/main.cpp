#include <cmath>
#include <fstream>
#include <iostream>
#include <queue>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// Weight ki unit type mein hi likhi hai (assumption: kilogram)
struct Kilograms { double value; };

enum class Priority { Low, Medium, High };

class Vehicle {
public:
    explicit Vehicle(Kilograms capacity) : capacity_(capacity) {}
    Kilograms capacity() const { return capacity_; }
    bool canCarry(Kilograms load) const { return load.value <= capacity_.value; }
private:
    Kilograms capacity_;
};

class Shipment {
public:
    Shipment(std::string id, std::string zone, Kilograms weight, Priority priority)
        : id_(id), zone_(zone), weight_(weight), priority_(priority) {}
    const std::string& id() const { return id_; }
    const std::string& zone() const { return zone_; }
    Kilograms weight() const { return weight_; }
    Priority priority() const { return priority_; }
private:
    std::string id_, zone_;
    Kilograms weight_;
    Priority priority_;
};

std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// Simple CSV split: quoted commas support nahi hai
std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> out;
    std::size_t start = 0, comma;
    while ((comma = line.find(',', start)) != std::string::npos) {
        out.push_back(trim(line.substr(start, comma - start)));
        start = comma + 1;
    }
    out.push_back(trim(line.substr(start)));
    return out;
}

bool positiveNumber(const std::string& text, double& out) {
    try {
        std::size_t used = 0;
        out = std::stod(text, &used);
        return used == text.size() && std::isfinite(out) && out > 0;
    } catch (const std::exception&) {
        return false;
    }
}

bool parsePriority(const std::string& text, Priority& out) {
    if (text == "low") out = Priority::Low;
    else if (text == "medium") out = Priority::Medium;
    else if (text == "high") out = Priority::High;
    else return false;
    return true;
}

// Khali string matlab row sahi hai
std::string checkRow(const std::vector<std::string>& f, const std::set<std::string>& seen) {
    if (f.size() != 5) return "expected 5 fields";
    for (const auto& value : f)
        if (value.empty()) return "missing value";
    if (seen.count(f[0])) return "duplicate shipment_id";
    double weight = 0, capacity = 0;
    Priority priority;
    if (!positiveNumber(f[2], weight)) return "weight must be a positive number";
    if (!parsePriority(f[3], priority)) return "priority must be low/medium/high";
    if (!positiveNumber(f[4], capacity)) return "vehicle_capacity must be a positive number";
    if (!Vehicle(Kilograms{capacity}).canCarry(Kilograms{weight})) return "weight exceeds vehicle_capacity";
    return "";
}

// Pehle high priority; same priority mein jo file mein pehle aaya (FIFO)
struct Queued {
    Shipment shipment;
    int order;
};
struct ServeLater {
    bool operator()(const Queued& a, const Queued& b) const {
        if (a.shipment.priority() != b.shipment.priority())
            return a.shipment.priority() < b.shipment.priority();
        return a.order > b.order;
    }
};

const char* name(Priority p) {
    if (p == Priority::High) return "high";
    if (p == Priority::Medium) return "medium";
    return "low";
}

struct FleetVehicle {
    std::string id, zone;
    Vehicle vehicle;
    double usedKg;
};

// Fleet file: vehicle_id,zone,capacity_kg
bool loadFleet(const char* path, std::vector<FleetVehicle>& fleet) {
    std::ifstream in(path);
    std::string line;
    const std::vector<std::string> header = {"vehicle_id", "zone", "capacity_kg"};
    if (!std::getline(in, line) || split(line) != header) return false;
    std::set<std::string> ids;
    while (std::getline(in, line)) {
        if (trim(line).empty()) continue;
        const auto f = split(line);
        double capacity = 0;
        if (f.size() != 3 || f[0].empty() || f[1].empty() ||
            !positiveNumber(f[2], capacity) || !ids.insert(f[0]).second) return false;
        fleet.push_back({f[0], f[1], Vehicle(Kilograms{capacity}), 0});
    }
    return !fleet.empty();
}

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Usage: shipments <input.csv> <fleet.csv> <output.csv>\n";
        return 1;
    }
    std::vector<FleetVehicle> fleet;
    if (!loadFleet(argv[2], fleet)) {
        std::cerr << "ERROR: missing or invalid fleet file\n";
        return 1;
    }
    std::ifstream in(argv[1]);
    if (!in) {
        std::cerr << "ERROR: cannot open input file\n";
        return 1;
    }
    std::string line;
    const std::vector<std::string> header =
        {"shipment_id", "zone", "weight", "priority", "vehicle_capacity"};
    if (!std::getline(in, line) || split(line) != header) {
        std::cerr << "ERROR: empty file or wrong header\n";
        return 1;
    }

    std::vector<Shipment> shipments;
    std::set<std::string> seen;
    std::ostringstream report;
    int rows = 0, rejected = 0, lineNo = 1;

    while (std::getline(in, line)) {
        ++lineNo;
        if (trim(line).empty()) continue;
        ++rows;
        const auto f = split(line);
        const std::string error = checkRow(f, seen);
        report << lineNo << ',' << f[0] << ','
               << (error.empty() ? "VALID" : "REJECTED") << ',' << error << '\n';
        if (!error.empty()) { ++rejected; continue; }
        Priority priority;
        parsePriority(f[3], priority);
        seen.insert(f[0]);
        shipments.emplace_back(f[0], f[1], Kilograms{std::stod(f[2])}, priority);
    }
    if (rows == 0) {
        std::cerr << "ERROR: no shipment records\n";
        return 1;
    }
    std::priority_queue<Queued, std::vector<Queued>, ServeLater> queue;
    int order = 0;
    for (const auto& shipment : shipments) queue.push({shipment, order++});

    std::ofstream out(argv[3]);
    out << "position,shipment_id,zone,weight_kg,priority,status,vehicle_id,reason\n";
    int allocated = 0, unallocated = 0;
    // Queue order mein har shipment ko usi zone ki pehli gaadi do jisme jagah ho
    for (int position = 1; !queue.empty(); ++position) {
        const Shipment s = queue.top().shipment;
        queue.pop();
        std::string vehicleId, reason = "no vehicle for zone";
        for (auto& v : fleet) {
            if (v.zone != s.zone()) continue;
            if (v.vehicle.canCarry(Kilograms{v.usedKg + s.weight().value})) {
                v.usedKg += s.weight().value;
                vehicleId = v.id;
                reason = "";
                break;
            }
            reason = "not enough remaining capacity";
        }
        if (vehicleId.empty()) ++unallocated; else ++allocated;
        out << position << ',' << s.id() << ',' << s.zone() << ',' << s.weight().value << ','
            << name(s.priority()) << ',' << (vehicleId.empty() ? "UNALLOCATED" : "ALLOCATED")
            << ',' << vehicleId << ',' << reason << '\n';
    }
    if (!out) {
        std::cerr << "ERROR: cannot write output file\n";
        return 1;
    }
    std::cout << report.str();
    std::cout << "Rows: " << rows << ", valid: " << shipments.size()
              << ", rejected: " << rejected << '\n';
    std::cout << "Allocated: " << allocated << ", unallocated: " << unallocated << '\n';
    for (const auto& v : fleet)
        std::cout << v.id << ": " << v.usedKg << '/' << v.vehicle.capacity().value << " kg\n";
}
