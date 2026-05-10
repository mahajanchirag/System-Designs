#include <iostream>
#include <vector>
#include <map>
#include <mutex>
#include <ctime>
#include <cmath>
#include <string>
using namespace std;

// ─── ENUMS ───────────────────────────────────────────

enum VehicleType { BIKE, CAR, TRUCK };
enum SpotStatus  { AVAILABLE, OCCUPIED };
enum SpotType    { SMALL, MEDIUM, LARGE };

// ─── VEHICLE ─────────────────────────────────────────

class Vehicle {
public:
    string licensePlate;
    VehicleType type;

    Vehicle(string plate, VehicleType t)
        : licensePlate(plate), type(t) {}
};

// ─── PRICING STRATEGY ────────────────────────────────

class PricingStrategy {
public:
    virtual double calculate(time_t entry, time_t exit,
                             VehicleType type) = 0;
    virtual ~PricingStrategy() {}
};

class HourlyPricing : public PricingStrategy {
public:
    double calculate(time_t entry, time_t exit, VehicleType type) {
        double hours = difftime(exit, entry) / 3600.0;
        if (hours < 0.01) hours = 1;  // testing ke liye minimum 1 hour
        double rate = (type == BIKE) ? 20 :
                      (type == CAR)  ? 40 : 80;
        return ceil(hours) * rate;
    }
};

// ─── PARKING SPOT ────────────────────────────────────

class ParkingSpot {
public:
    string spotId;
    SpotType type;
    SpotStatus status;
    Vehicle* vehicle;
    mutex spotMutex;

    ParkingSpot(string id, SpotType t)
        : spotId(id), type(t), status(AVAILABLE), vehicle(nullptr) {}

    bool park(Vehicle* v) {
        lock_guard<mutex> lock(spotMutex);
        if (status == OCCUPIED) return false;
        vehicle = v;
        status = OCCUPIED;
        return true;
    }

    void unpark() {
        lock_guard<mutex> lock(spotMutex);
        vehicle = nullptr;
        status = AVAILABLE;
    }
};

// ─── TICKET ──────────────────────────────────────────

class Ticket {
public:
    string ticketId;
    Vehicle* vehicle;
    ParkingSpot* spot;
    time_t entryTime;
    time_t exitTime;
    double amount;

    Ticket(string id, Vehicle* v, ParkingSpot* s)
        : ticketId(id), vehicle(v), spot(s), amount(0), exitTime(0) {
        entryTime = time(nullptr);
    }
};

// ─── FLOOR ───────────────────────────────────────────

class Floor {
public:
    int floorNo;
    vector<ParkingSpot*> spots;

    Floor(int num) : floorNo(num) {}

    void addSpot(ParkingSpot* spot) {
        spots.push_back(spot);
    }

    // Vehicle type ke hisaab se available spot dhundho
    ParkingSpot* findAvailable(VehicleType type) {
        SpotType required = (type == BIKE)  ? SMALL  :
                            (type == CAR)   ? MEDIUM : LARGE;
        for (auto* s : spots) {
            if (s->status == AVAILABLE && s->type == required)
                return s;
        }
        return nullptr;
    }
};

// ─── PARKING LOT — SINGLETON ─────────────────────────

class ParkingLot {
private:
    static ParkingLot* instance;
    vector<Floor*> floors;
    PricingStrategy* pricing;
    map<string, Ticket*> activeTickets;
    int ticketCounter = 0;

    // Private constructor — Singleton
    ParkingLot() {
        pricing = new HourlyPricing();
    }

public:
    // Copy ban na sake — Singleton rule
    ParkingLot(const ParkingLot&) = delete;
    ParkingLot& operator=(const ParkingLot&) = delete;

    static ParkingLot* getInstance() {
        if (!instance) instance = new ParkingLot();
        return instance;
    }

    void addFloor(Floor* f) {
        floors.push_back(f);
    }

    // Car aati hai — ticket milti hai
    Ticket* entry(Vehicle* v) {
        for (auto* f : floors) {
            ParkingSpot* spot = f->findAvailable(v->type);
            if (spot) {
                spot->park(v);
                string id = "TKT-" + to_string(++ticketCounter);
                Ticket* t = new Ticket(id, v, spot);
                activeTickets[id] = t;
                cout << "Parked at spot " << spot->spotId
                     << " | Ticket: " << id << endl;
                return t;
            }
        }
        cout << "Parking full for this vehicle type!" << endl;
        return nullptr;
    }

    // Car jaati hai — payment hoti hai
    double exit(string ticketId) {
        if (activeTickets.find(ticketId) == activeTickets.end()) {
            cout << "Invalid ticket!" << endl;
            return 0;
        }
        Ticket* t = activeTickets[ticketId];
        t->exitTime = time(nullptr);
        t->amount = pricing->calculate(
            t->entryTime, t->exitTime, t->vehicle->type);
        t->spot->unpark();
        activeTickets.erase(ticketId);
        cout << "Amount due: Rs." << t->amount << endl;
        return t->amount;
    }

    // Pricing strategy change karo — Strategy pattern
    void setPricing(PricingStrategy* p) {
        pricing = p;
    }
};

ParkingLot* ParkingLot::instance = nullptr;

// ─── MAIN ────────────────────────────────────────────

int main() {
    // Setup — floors aur spots banao
    ParkingLot* lot = ParkingLot::getInstance();

    Floor* f1 = new Floor(1);
    f1->addSpot(new ParkingSpot("F1-S1", SMALL));   // Bike
    f1->addSpot(new ParkingSpot("F1-S2", SMALL));   // Bike
    f1->addSpot(new ParkingSpot("F1-S3", MEDIUM));  // Car
    f1->addSpot(new ParkingSpot("F1-S4", MEDIUM));  // Car
    f1->addSpot(new ParkingSpot("F1-S5", LARGE));   // Truck
    lot->addFloor(f1);

    Floor* f2 = new Floor(2);
    f2->addSpot(new ParkingSpot("F2-S1", MEDIUM));  // Car
    f2->addSpot(new ParkingSpot("F2-S2", MEDIUM));  // Car
    lot->addFloor(f2);

    // Vehicles aate hain
    Vehicle car1("MH-01-AB-1234", CAR);
    Vehicle bike1("MH-02-CD-5678", BIKE);
    Vehicle truck1("MH-03-EF-9012", TRUCK);

    // Entry
    Ticket* t1 = lot->entry(&car1);   // Car park hui
    Ticket* t2 = lot->entry(&bike1);  // Bike park hui
    Ticket* t3 = lot->entry(&truck1); // Truck park hui

    // Exit
    if (t1) lot->exit(t1->ticketId);
    if (t2) lot->exit(t2->ticketId);
    if (t3) lot->exit(t3->ticketId);

    // Singleton test — same instance?
    ParkingLot* lot2 = ParkingLot::getInstance();
    cout << "Same instance: " << (lot == lot2 ? "Yes" : "No") << endl;

    return 0;
}
