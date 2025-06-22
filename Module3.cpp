//OS PROJECT 
//ARMISH TAUQIR & AREEJ FAHIM
//23I-0786 & 23I-0504
//CS-B

#include <iostream>
#include <vector>
#include <string>
#include <queue>
#include <iomanip>
#include <thread>
#include <ctime>
#include <cstdlib>
#include <algorithm>
#include <random>
#include <unistd.h>
#include <semaphore.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include<SFML/Graphics.hpp>
#include<SFML/Window.hpp>

using namespace std;

//assigns number to each of them 
enum planetype { COMMERCIAL, CARGO, MILITARY, MEDICAL };
enum planephase { HOLDING, APPROACH, LANDING, TAXI, GATE, TAKEOFF_ROLL, CLIMB, CRUISE };
enum runwaytype { RWY_A, RWY_B, RWY_C };
enum direction { NORTH, SOUTH, EAST, WEST };

//defined min and max speeds for each phase here
//all speeds have been adjusted to as to allow avns
#define MINHOLDINGSPEED 400 // no avn on below
#define MAXHOLDINGSPEED 605 //above 600 avn

#define MINAPPROACHSPEED 235 //below 240 avn
#define MAXAPPROACHSPEED 295 // above 290 avn

#define MINLANDINGSPEED 25 //below 30 avn
#define MAXLANDINGSPEED 245 // above 240 avn

#define MINTAXISPEED 15	//no avn on below 15
#define MAXTAXISPEED 35	// above 30 avn

#define MINGATESPEED 0 //min 0
#define MAXGATESPEED 15 //avn above 10

#define MINTAKEOFFSPEED 0 //no avn below
#define MAXTAKEOFFSPEED 295 //avn above 290

#define MINCLIMBSPEED 250 //no avn below
#define MAXCLIMBSPEED 468 //avn above 463

#define MINCRUISESPEED 795 //below 800 avn
#define MAXCRUISESPEED 905 //above 900 avn

// Classes 
class airline
{
public:
	string name;
	planetype type;
	int totalplanes;
	int activeflights;

	airline(string n, planetype t, int total, int active) : name(n), type(t), totalplanes(total), activeflights(active) 
	{
	}
};

class runway
{
public:
	runwaytype type;
	string rwydescription;
	sem_t rwysemaphore;
	bool occupied;
	string occupiedID;

	runway(runwaytype t, const string& align) : type(t), rwydescription(align), occupied(false), occupiedID("") 
	{
	}
	
	void lockrwy()
	{
		sem_wait(&rwysemaphore);
		
		occupied = true;
	}
	
	void unlockrwy()
	{
		sem_post(&rwysemaphore);
		
		occupied = false;
	}
};

class directionrules
{
public:
	direction dir;
	string flightype;
	double spawntimes;
	double probemergency;

	directionrules(direction d, string type, double freq, double prob) : dir(d), flightype(type), spawntimes(freq), probemergency(prob) 
	{
	}
};

class speedlims
{
public:
	planephase phase;
	int minspeed;
	int maxspeed;
	string violationdesc;

	speedlims(planephase p, int minS, int maxS, const string& rule) : phase(p), minspeed(minS), maxspeed(maxS), violationdesc(rule) 
	{
	}
};

class aircraft
{
public:
	string flightID;
	string flightairlinename;
	planetype type; 
	direction flightdir;
	planephase phase;
	runwaytype assignedrunway;
	int currentspeed;
	bool AVN;
	bool emergency;
	bool faultiness;
	bool assigned;
	pthread_t flightTID;
	bool completed; 
	int priority;	// emergency/medical > military(vip) > cargo > commerical
    sf::Vector2f position;
	
	aircraft(string id, string airline, planetype t, direction d, planephase ph, int prior)
		: flightID(id), flightairlinename(airline), type(t), flightdir(d),
		  phase(ph), assignedrunway(RWY_C), currentspeed(0), AVN(false),
		  emergency(false), faultiness(false), assigned(false), priority(prior),completed(false), position(-100, -100) 
	{
	}
};

class AVN 
{
    public:
        string avnID;
        string airlinename;
        string flightID;
        string flighttype;
        float recordedspeed;
        float speedlimit;
        string issuedatetime;
        float amtfined;
        string paymentstatus; // unpaid, paid, overdue
        string fineduedate;
    
        AVN(string airline, string flightNum, string type, float speed, float limit) 
        {
            airlinename = airline;
            flightID = flightNum;
            flighttype = type;
            recordedspeed = speed;
            speedlimit = limit;
            paymentstatus = "unpaid";
            generateAVNdetails();
            calcfineamt();
        }
    
        void generateAVNdetails() 
        {
            time_t now = time(0);
            tm *ltm = localtime(&now);
    
            char buffer[20];
            strftime(buffer, sizeof(buffer), "%Y%m%d%H%M%S", ltm);
            avnID = flightID + buffer;
            issuedatetime = string(buffer);
    
            now += 3 * 24 * 60 * 60; // 3 days
            ltm = localtime(&now);
            strftime(buffer, sizeof(buffer), "%Y-%m-%d", ltm);
            fineduedate = string(buffer);
        }
    
        void calcfineamt() 
        {
            if (flighttype == "Commercial") amtfined = 500000;
            else if (flighttype == "Cargo") amtfined = 700000;
            else amtfined = 600000; // default
            amtfined += amtfined * 0.15; // 15% service fee
        }
    
        void display() 
        {
            cout << "AVN ID: " << avnID << endl;
            cout << "Airline: " << airlinename << ", Flight #: " << flightID << endl;
            cout << "Aircraft: " << flighttype << ", Speed: " << recordedspeed << "/" << speedlimit << endl;
            cout << "Issued: " << issuedatetime << ", Due: " << fineduedate << endl;
            cout << "Fine: PKR " << fixed << setprecision(2) << amtfined << ", Payment: " << paymentstatus << endl << endl;
        }
    };
    
// struct for threading arguments
struct flightthreadinfo
{
	aircraft* flight;
	runway* assignedrunway;
};

// struct for priority queue
struct compareflightpriority
{
    bool operator()(aircraft* a, aircraft* b) const
    {
        int prioA = a->priority;
        int prioB = b->priority;

        if (prioA == prioB)
        {
			return false;	// for fcfs
		}

        return prioA < prioB;
    }
};

priority_queue<aircraft*, vector<aircraft*>, compareflightpriority> QA;
priority_queue<aircraft*, vector<aircraft*>, compareflightpriority> QB;
priority_queue<aircraft*, vector<aircraft*>, compareflightpriority> QC;

//for SFML
std::map<planephase, sf::Vector2f> RWYAphasepositions;
std::map<planephase, sf::Vector2f> RWYBphasepositions;
std::map<planephase, sf::Vector2f> RWYCphasepositions;

void queuechecker(runway* rwy);

// initialization functions 
vector<airline> initairline()
{
	vector<airline> airlines;
	airlines.push_back(airline("PIA", COMMERCIAL, 6, 4));
	airlines.push_back(airline("AirBlue", COMMERCIAL, 4, 4));
	airlines.push_back(airline("FedEx", CARGO, 3, 2));
	airlines.push_back(airline("Pakistan Airforce", MILITARY, 2, 1));
	airlines.push_back(airline("Blue Dart", CARGO, 2, 2));
	airlines.push_back(airline("AghaKhan Air", MEDICAL, 2, 1));
	return airlines;
}

vector<runway> initrunways()
{
	vector<runway> runways;
	runways.push_back(runway(RWY_A, "North-South (Arrivals)"));
	runways.push_back(runway(RWY_B, "East-West (Departures)"));
	runways.push_back(runway(RWY_C, "Flexible (Cargo/Emergency/Overflow)"));
	return runways;
}

vector<directionrules> initdirection()
{
	vector<directionrules> rules;
	rules.push_back(directionrules(NORTH, "International Arrivals", 3.0, 0.10));
	rules.push_back(directionrules(SOUTH, "Domestic Arrivals", 2.0, 0.05));
	rules.push_back(directionrules(EAST, "International Departures", 2.5, 0.15));
	rules.push_back(directionrules(WEST, "Domestic Departures", 4.0, 0.20));
	return rules;
}

vector<speedlims> initspeed()
{
	vector<speedlims> limits;
	limits.push_back(speedlims(HOLDING, 400, 600, "Too fast to approach (>600)"));
	limits.push_back(speedlims(APPROACH, 240, 290, "Below 240 or above 290"));
	limits.push_back(speedlims(LANDING, 30, 240, "Above 240 or below 30"));
	limits.push_back(speedlims(TAXI, 15, 30, "Above 30"));
	limits.push_back(speedlims(GATE, 0, 10, "Above 10"));
	limits.push_back(speedlims(TAKEOFF_ROLL, 0, 290, "Above 290"));
	limits.push_back(speedlims(CLIMB, 250, 463, "Above 463"));
	limits.push_back(speedlims(CRUISE, 800, 900, "Outside 800–900"));
	return limits;
}

planephase randomphase(direction dir)
{
	if (dir == NORTH || dir == SOUTH)
	{
		return HOLDING;
	}
	else
	{
		return GATE;
	}
}

direction randomdirection()
{
	int dir = rand() % 4;

	switch (dir) 
	{
		case 0: 
		{
			return NORTH;
		}
		case 1: 
		{
			return SOUTH;
		}
		case 2: 
		{
			return EAST;
		}
		case 3: 
		{
			return WEST;
		}
	}

	return NORTH;
}

vector<aircraft> initaircrafts()
{
	vector<aircraft> totalaircrafts;

	srand(time(0));

	// PIA (Commercial) - 6 aircrafts
	for (int i = 0; i < 6; ++i) 
	{
		direction dir = randomdirection();
		totalaircrafts.push_back(aircraft("PK10" + std::to_string(i + 1), "PIA", COMMERCIAL, dir, randomphase(dir), 1));
	}

	// AirBlue (Commercial) - 4 flights
	for (int i = 0; i < 4; ++i) 
	{
		direction dir = randomdirection();
		totalaircrafts.push_back(aircraft("AB20" + std::to_string(i + 1), "AirBlue", COMMERCIAL, dir, randomphase(dir), 1));
	}

	// FedEx (Cargo) - 3 flights
	for (int i = 0; i < 3; ++i) 
	{
		direction dir = randomdirection();
		totalaircrafts.push_back(aircraft("FD30" + std::to_string(i + 1), "FedEx", CARGO, dir, randomphase(dir), 2));
	}

	// Pakistan Airforce (Military) - 2 flights
	for (int i = 0; i < 2; ++i) 
	{
		direction dir = randomdirection();
		totalaircrafts.push_back(aircraft("PAF00" + std::to_string(i + 1), "Pakistan Airforce", MILITARY, dir, randomphase(dir), 3));
	}

	// Blue Dart (Cargo) - 2 flights
	for (int i = 0; i < 2; ++i) 
	{
		direction dir = randomdirection();
		totalaircrafts.push_back(aircraft("BD40" + std::to_string(i + 1), "Blue Dart", CARGO, dir, randomphase(dir), 2));
	}

	// AghaKhan Air (Medical) - 2 flights
	for (int i = 0; i < 2; ++i) 
	{
		direction dir = randomdirection();
		totalaircrafts.push_back(aircraft("AK50" + std::to_string(i + 1), "AghaKhan Air", MEDICAL, dir, randomphase(dir), 4));
	}

	return totalaircrafts;
}

vector<aircraft> initflights(vector<aircraft> &totalaircrafts)
{
	vector<aircraft> flights;
	srand(time(0));

	int numFlights = 5 + rand() % 15;

	vector<int> indices(totalaircrafts.size());
	for (int i = 0; i < totalaircrafts.size(); ++i) 
	{
		indices[i] = i;
	}

	random_device rd;
	mt19937 g(rd());
	shuffle(indices.begin(), indices.end(), g);

	bool cargopicked = false;
	for (int i = 0; i < numFlights; ++i) 
	{
		aircraft selected = totalaircrafts[indices[i]];
		flights.push_back(selected);
		if (selected.type == CARGO)
		{
			cargopicked = true;
		}
	}

	if (!cargopicked) 
	{
		for (int i = numFlights; i < indices.size(); ++i) 
		{
			if (totalaircrafts[indices[i]].type == CARGO)
			{
				flights[rand() % flights.size()] = totalaircrafts[indices[i]];
				break;
			}
		}
	}

	return flights;
}

// function for displaying details
void displaydetails(vector<airline>& airlines, vector<runway>& runways, vector<directionrules>& directions, vector<speedlims>& speedrules, vector<aircraft>& flights)
{
	cout << "\n=== Airlines ===\n";
	for (int i = 0; i < airlines.size(); i++)
	{
		string flighttype;
		if (airlines[i].type == COMMERCIAL)
		{
			flighttype = "Commercial";
		}
		else if (airlines[i].type == CARGO)
		{
			flighttype = "Cargo";
		}
		else if (airlines[i].type == MILITARY)
		{
			flighttype = "Military";
		}
		else
		{
			flighttype = "Medical";
		}

		cout << airlines[i].name << " | Type: " << flighttype
			<< " | aircrafts: " << airlines[i].totalplanes
			<< " | Flights Active: " << airlines[i].activeflights << '\n';
	}

	cout << "\n=== Runways ===\n";
	for (int i = 0; i < runways.size(); i++)
	{
		string nameofrunway;
		if (runways[i].type == RWY_A)
		{
			nameofrunway = "A";
		}
		else if (runways[i].type == RWY_B)
		{
			nameofrunway = "B";
		}
		else
		{
			nameofrunway = "C";
		}

		cout << "Runway " << nameofrunway
			<< " | " << runways[i].rwydescription
			<< " | In Use: " << (runways[i].occupied ? "Yes" : "No")
			<< " | Flight: " << (runways[i].occupiedID.empty() ? "None" : runways[i].occupiedID) << '\n';
	}

	cout << "\n=== Direction Rules ===\n";
	for (int i = 0; i < directions.size(); i++)
	{
		string direct;
		if (directions[i].dir == NORTH)
		{
			direct = "North";
		}
		else if (directions[i].dir == SOUTH)
		{
			direct = "South";
		}
		else if (directions[i].dir == EAST)
		{
			direct = "East";
		}
		else
		{
			direct = "West";
		}

		cout << direct << " | " << directions[i].flightype
			<< " | Every " << directions[i].spawntimes << " min"
			<< " | Emergency Chance: " << directions[i].probemergency * 100 << "%\n";
	}

	cout << "\n=== Speed Rules ===\n";
	for (int i = 0; i < speedrules.size(); i++)
	{
		cout << "Phase " << speedrules[i].phase
			<< " | Min: " << speedrules[i].minspeed
			<< " | Max: " << speedrules[i].maxspeed
			<< " | Rule: " << speedrules[i].violationdesc << '\n';
	}

	cout << "\n=== Flights ===\n";
	for (int i = 0; i < flights.size(); i++)
	{
		string flighttype;
		if (flights[i].type == COMMERCIAL)
		{
			flighttype = "Commercial";
		}
		else if (flights[i].type == CARGO)
		{
			flighttype = "Cargo";
		}
		else if (flights[i].type == MILITARY)
		{
			flighttype = "Military";
		}
		else
		{
			flighttype = "Medical";
		}

		string direct;
		if (flights[i].flightdir == NORTH)
		{
			direct = "North";
		}
		else if (flights[i].flightdir == SOUTH)
		{
			direct = "South";
		}
		else if (flights[i].flightdir == EAST)
		{
			direct = "East";
		}
		else
		{
			direct = "West";
		}

		cout << flights[i].flightID << " | airline: " << flights[i].flightairlinename
			<< " | Type: " << flighttype
			<< " | direction: " << direct
			<< " | Phase: " << flights[i].phase
			<< " | Speed: " << flights[i].currentspeed
			<< " | AVN: " << (flights[i].AVN ? "Issued" : "None")
			<< " | Emergency: " << (flights[i].emergency ? "Yes" : "No")
			<< " | Faulty: " << (flights[i].faultiness ? "Yes" : "No") << '\n';
	}
}

void initphasepositions() 
{
    // Runway A (Arrivals)
    RWYAphasepositions = 
    {
        {HOLDING,  {1430, 200}},    // just above the line for visual alignment
        {APPROACH, {1230, 200}},
        {LANDING,  {930, 200}},
        {TAXI,     {630, 200}},
        {GATE,     {330, 200}}
    };

    // Runway B (Departures)
    RWYBphasepositions = 
    {
        {GATE,         {330, 400}},
        {TAXI,         {630, 400}},
        {TAKEOFF_ROLL, {930, 400}},
        {CLIMB,        {1230, 400}},
        {CRUISE,       {1430, 400}}
    };

    // Runway C (Overflow/Emergency)
    RWYCphasepositions = 
    {
        {HOLDING,      {1430, 600}},
        {APPROACH,     {1230, 600}},
        {LANDING,      {930, 600}},
        {TAXI,         {630, 600}},
        {GATE,         {330, 600}},
        {TAKEOFF_ROLL, {930, 600}},
        {CLIMB,        {1230, 600}},
        {CRUISE,       {1430, 600}}
    };
}

int genspeed(int min, int max) 
{
    return min + rand() % (max - min + 1);
}

aircraft* popflightfromqueue(runway* rwy)
{
	priority_queue<aircraft*, vector<aircraft*>, compareflightpriority>* currentq = nullptr;

	if (rwy->type == RWY_A)
	{
		currentq = &QA;
	}
	else if (rwy->type == RWY_B)
	{
		currentq = &QB;
	}
	else if (rwy->type == RWY_C)
	{
		currentq = &QC;
	}

	if (!currentq || currentq->empty())
	{
		return nullptr;
	}

	vector<aircraft*> temp;
	int maxprior = -1;

	while (!currentq->empty())
	{
		aircraft* f = currentq->top();
		currentq->pop();
		temp.push_back(f);
		if (f->priority > maxprior)
		{
			maxprior = f->priority;
		}
	}

	int removethisindex = -1;
	for (int i = temp.size() - 1; i >= 0; --i)
	{
		if (temp[i]->priority == maxprior)
		{
			removethisindex = i;
			break;
		}
	}

	if (removethisindex == -1)
	{
		return nullptr;
	}

	aircraft* highestpriorflight = temp[removethisindex];

	for (int i = 0; i < temp.size(); ++i)
	{
		if (i != removethisindex)
		{
			currentq->push(temp[i]);
		}
	}

	return highestpriorflight;
}

void setupfifo() 
{
    const char* avnfifo = "/tmp/avnfifo";
    const char* avnhistoryfifo = "/tmp/avnhistoryfifo";
    mkfifo(avnfifo, 0666); 
    mkfifo(avnhistoryfifo, 0666);

}

void sendAVNthroughfifos(const AVN& avn)
{
    string data =
        avn.avnID + "|" +
        avn.airlinename + "|" +
        avn.flightID + "|" +
        avn.flighttype + "|" +
        to_string(avn.recordedspeed) + "|" +
        to_string(avn.speedlimit) + "|" +
        avn.issuedatetime + "|" +
        avn.fineduedate + "|" +
        to_string((int)avn.amtfined) + "|" +
        avn.paymentstatus + "\n";

    const char* fifo1 = "/tmp/avnfifo";
    const char* fifo2 = "/tmp/avnhistoryfifo";

    int fd1 = open(fifo1, O_WRONLY | O_NONBLOCK);
    if (fd1 != -1) 
    {
        write(fd1, data.c_str(), data.length());
        close(fd1);
    }

    int fd2 = open(fifo2, O_WRONLY | O_NONBLOCK);
    if (fd2 != -1) 
    {
        write(fd2, data.c_str(), data.length());
        close(fd2);
    }
}

void checkforviolation(aircraft* flight, const vector<speedlims>& speedrules)
{
    for (int i = 0; i < speedrules.size(); ++i)
    {
        if (flight->phase == speedrules[i].phase)
        {
            if (flight->currentspeed < speedrules[i].minspeed || flight->currentspeed > speedrules[i].maxspeed)
            {
                flight->AVN = true;
                cout << "\n  VIOLATION DETECTED!\n";
                cout << "Flight " << flight->flightID << " | Phase: " << speedrules[i].phase
                     << " | Speed: " << flight->currentspeed << " km/h\n";
                cout << "Reason: " << speedrules[i].violationdesc << "\n";
    
                string flighttypestring;
                if (flight->type == COMMERCIAL)
                {
                    flighttypestring = "Commercial";
                } 
                else if (flight->type == CARGO) 
                {
                    flighttypestring = "Cargo";
                }
                else 
                {
                    flighttypestring = "Other";
                }
    
                AVN newAVN(flight->flightairlinename, flight->flightID, flighttypestring,
                           flight->currentspeed, speedrules[i].maxspeed);
    
                sendAVNthroughfifos(newAVN);
            }

            else
            {
                flight->AVN = false;
            }
            break;
        }
    }
}

void* arrivalflightthread(void* info) 
{
    flightthreadinfo* data = (flightthreadinfo*)info;
    aircraft* flight = data->flight;
    runway* rwy = data->assignedrunway;
    flight->assignedrunway = rwy->type;

    rwy->lockrwy();
    rwy->occupied = true;
    rwy->occupiedID = flight->flightID;

    // HOLDING
    flight->phase = HOLDING;
    flight->currentspeed = genspeed(MINHOLDINGSPEED, MAXHOLDINGSPEED);
    checkforviolation(flight, initspeed()); 
    if (flight->assignedrunway == RWY_A)
    {
        flight->position = RWYAphasepositions[flight->phase];
    }
    else if (flight->assignedrunway == RWY_B)
    {
        flight->position = RWYBphasepositions[flight->phase];
    }
    else
    {
        flight->position = RWYCphasepositions[flight->phase];
    }
    cout << "Flight " << flight->flightID << " | Phase: HOLDING | Speed: " << flight->currentspeed << " km/h\n";
    sleep(7);

    // APPROACH
    flight->phase = APPROACH;
    flight->currentspeed = genspeed(MINAPPROACHSPEED, MAXAPPROACHSPEED);
    checkforviolation(flight, initspeed()); 
    if (flight->assignedrunway == RWY_A)
    {
        flight->position = RWYAphasepositions[flight->phase];
    }
    else if (flight->assignedrunway == RWY_B)
    {
        flight->position = RWYBphasepositions[flight->phase];
    }
    else
    {
        flight->position = RWYCphasepositions[flight->phase];
    }
    cout << "Flight " << flight->flightID << " | Phase: APPROACH | Speed: " << flight->currentspeed << " km/h\n";
    sleep(7);

    // LANDING (Fixed speed)
    flight->phase = LANDING;
    flight->currentspeed = MINLANDINGSPEED;
    checkforviolation(flight, initspeed()); 
    if (flight->assignedrunway == RWY_A)
    {
        flight->position = RWYAphasepositions[flight->phase];
    }
    else if (flight->assignedrunway == RWY_B)
    {
        flight->position = RWYBphasepositions[flight->phase];
    }
    else
    {
        flight->position = RWYCphasepositions[flight->phase];
    }
    cout << "Flight " << flight->flightID << " | Phase: LANDING | Speed: " << flight->currentspeed << " km/h\n";
    sleep(7);

    // TAXI
    flight->phase = TAXI;
    flight->currentspeed = genspeed(MINTAXISPEED, MAXTAXISPEED);
    checkforviolation(flight, initspeed()); 
    if (flight->assignedrunway == RWY_A)
    {
        flight->position = RWYAphasepositions[flight->phase];
    }
    else if (flight->assignedrunway == RWY_B)
    {
        flight->position = RWYBphasepositions[flight->phase];
    }
    else
    {
        flight->position = RWYCphasepositions[flight->phase];
    }
    cout << "Flight " << flight->flightID << " | Phase: TAXI | Speed: " << flight->currentspeed << " km/h\n";
    sleep(7);

    // GATE
    flight->phase = GATE;
    flight->currentspeed = genspeed(MINGATESPEED, MAXGATESPEED);
    checkforviolation(flight, initspeed()); 
    if (flight->assignedrunway == RWY_A)
    {
        flight->position = RWYAphasepositions[flight->phase];
    }
    else if (flight->assignedrunway == RWY_B)
    {
        flight->position = RWYBphasepositions[flight->phase];
    }
    else
    {
        flight->position = RWYCphasepositions[flight->phase];
    }
    cout << "Flight " << flight->flightID << " | Phase: GATE | Speed: " << flight->currentspeed << " km/h\n";
    sleep(7);
    
    flight->completed = true;

    rwy->occupied = false;
    rwy->occupiedID = "";
    rwy->unlockrwy();

    cout << "Flight " << flight->flightID << " has successfully landed and reached the gate Alhumdulilah!!\n";

	queuechecker(rwy);

    delete data;  
    pthread_exit(NULL);
}

void* departureflightthread(void* info) 
{
    flightthreadinfo* data = (flightthreadinfo*)info;
    aircraft* flight = data->flight;
    runway* rwy = data->assignedrunway;
    flight->assignedrunway = rwy->type;
    
    rwy->lockrwy();
    rwy->occupied = true;
    rwy->occupiedID = flight->flightID;

    // GATE
    flight->phase = GATE;
    flight->currentspeed = genspeed(MINGATESPEED, MAXGATESPEED);
    checkforviolation(flight, initspeed()); 
    if (flight->assignedrunway == RWY_A)
    {
        flight->position = RWYAphasepositions[flight->phase];
    }
    else if (flight->assignedrunway == RWY_B)
    {
        flight->position = RWYBphasepositions[flight->phase];
    }
    else
    {
        flight->position = RWYCphasepositions[flight->phase];
    }
    cout << "Flight " << flight->flightID << " | Phase: GATE | Speed: " << flight->currentspeed << " km/h\n";
    sleep(7);

    // TAXI
    flight->phase = TAXI;
    flight->currentspeed = genspeed(MINTAXISPEED, MAXTAXISPEED);
    checkforviolation(flight, initspeed()); 
    if (flight->assignedrunway == RWY_A)
    {
        flight->position = RWYAphasepositions[flight->phase];
    }
    else if (flight->assignedrunway == RWY_B)
    {
        flight->position = RWYBphasepositions[flight->phase];
    }
    else
    {
        flight->position = RWYCphasepositions[flight->phase];
    }
    cout << "Flight " << flight->flightID << " | Phase: TAXI | Speed: " << flight->currentspeed << " km/h\n";
    sleep(7);

    // TAKEOFF ROLL
    flight->phase = TAKEOFF_ROLL;
    flight->currentspeed = genspeed(MINTAKEOFFSPEED, MAXTAKEOFFSPEED);
    checkforviolation(flight, initspeed()); 
    if (flight->assignedrunway == RWY_A)
    {
        flight->position = RWYAphasepositions[flight->phase];
    }
    else if (flight->assignedrunway == RWY_B)
    {
        flight->position = RWYBphasepositions[flight->phase];
    }
    else
    {
        flight->position = RWYCphasepositions[flight->phase];
    }
    cout << "Flight " << flight->flightID << " | Phase: TAKEOFF ROLL | Speed: " << flight->currentspeed << " km/h\n";
    sleep(7);

    // CLIMB
    flight->phase = CLIMB;
    flight->currentspeed = genspeed(MINCLIMBSPEED, MAXCLIMBSPEED);
    checkforviolation(flight, initspeed()); 
    if (flight->assignedrunway == RWY_A)
    {
        flight->position = RWYAphasepositions[flight->phase];
    }
    else if (flight->assignedrunway == RWY_B)
    {
        flight->position = RWYBphasepositions[flight->phase];
    }
    else
    {
        flight->position = RWYCphasepositions[flight->phase];
    }
    cout << "Flight " << flight->flightID << " | Phase: CLIMB | Speed: " << flight->currentspeed << " km/h\n";
    sleep(7);

    // CRUISE
    flight->phase = CRUISE;
    flight->currentspeed = genspeed(MINCRUISESPEED, MAXCRUISESPEED);
    checkforviolation(flight, initspeed()); 
    if (flight->assignedrunway == RWY_A)
    {
        flight->position = RWYAphasepositions[flight->phase];
    }
    else if (flight->assignedrunway == RWY_B)
    {
        flight->position = RWYBphasepositions[flight->phase];
    }
    else
    {
        flight->position = RWYCphasepositions[flight->phase];
    }
    cout << "Flight " << flight->flightID << " | Phase: CRUISE | Speed: " << flight->currentspeed << " km/h\n";
    sleep(7);
    
    flight->completed = true;

    rwy->occupied = false;
    rwy->occupiedID = "";
    rwy->unlockrwy();

    cout << "Flight " << flight->flightID << " has successfully taken off and reached cruise phase Alhumdulilah!!\n";

	queuechecker(rwy);

    delete data;
    pthread_exit(NULL);
}

void queuechecker(runway* rwy)
{
	aircraft* flight = popflightfromqueue(rwy);

	if(flight==nullptr)
	{
		return;
	}

	flightthreadinfo* info = new flightthreadinfo;
    info->flight = flight;
    info->assignedrunway = rwy;

	if(flight->phase == HOLDING)
	{
		//arrival
		pthread_create(&flight->flightTID, nullptr, arrivalflightthread, (void*)info);
	}
	else 
	{
		pthread_create(&flight->flightTID, nullptr, departureflightthread, (void*)info);
	}

	cout << "Flight " << flight->flightID << " (" << flight->flightairlinename 
		<< ") popped from queue and assigned to runway " << rwy->type 
		<< ".\n";

}

void handlegroundfaults(priority_queue<aircraft*, vector<aircraft*>, compareflightpriority>& queue, const string& rwyname)
{
    priority_queue<aircraft*, vector<aircraft*>, compareflightpriority> updatedQueue;
    while (!queue.empty())
    {
        aircraft* flight = queue.top();
        queue.pop();

        bool hasFault = (rand() % 100) < 20; // 20% chance

        if (hasFault)
        {
            flight->faultiness = true;
            cout << "Flight " << flight->flightID << " removed from " << rwyname << " due to ground fault.\n";
        }
        else
        {
            updatedQueue.push(flight);
        }
    }
    queue = updatedQueue;
}

void assignrunway(aircraft* flight, runwaytype rwtype, vector<runway>& rw, int elapsedtime)
{
    runway* assignedrunway = nullptr;
    for (int i = 0; i < rw.size(); ++i)
    {
        if (rw[i].type == rwtype)
        {
            assignedrunway = &rw[i];
            break;
        }
    }

    if (assignedrunway->occupied)
    {
        if (rwtype == RWY_A)
        {
            QA.push(flight);
        }
        else if (rwtype == RWY_B)
        {
            QB.push(flight);
        }
        else if (rwtype == RWY_C)
        {
            QC.push(flight);
        }

        cout << "Runway busy! Flight " << flight->flightID << " has been added to queue for Runway " << rwtype << ". Estimated wait time: ";

        int queuesize = 0;
        if (rwtype == RWY_A) 
        {
            queuesize = QA.size();
        }
        else if (rwtype == RWY_B) 
        {
            queuesize = QB.size();
        }
        else if (rwtype == RWY_C) 
        {
            queuesize = QC.size();
        }

        cout << queuesize * 35 << " seconds\n";
        flight->assigned = true;
    }

    else
    {
        assignedrunway->occupied = true;
        assignedrunway->occupiedID = flight->flightID;

        flightthreadinfo* info = new flightthreadinfo;
        info->flight = flight;
        info->assignedrunway = assignedrunway;

        if (flight->phase == HOLDING)
        {
            pthread_create(&flight->flightTID, nullptr, arrivalflightthread, (void*)info);
        }
        else
        {
            pthread_create(&flight->flightTID, nullptr, departureflightthread, (void*)info);
        }

        cout << "Flight " << flight->flightID << " (" << flight->flightairlinename
            << ") assigned to runway " << rwtype
            << " at simulation time " << elapsedtime << " seconds.\n";

        flight->assigned = true;
    }
}

bool checkemergency(priority_queue<aircraft*, vector<aircraft*>, compareflightpriority> q) 
{
    while (!q.empty()) 
    {
        aircraft* f = q.top();
        if (f->priority == 4)
        {
            return true;
        }
        q.pop();
    }
    return false;
}

void pickandscheduleflights(vector<aircraft>& flights, int elapsedtime, vector<runway>& rw) 
{

    handlegroundfaults(QA, "Runway A");
    handlegroundfaults(QC, "Runway C");
    vector<aircraft*> schedulecandidates;

    if (elapsedtime == 180) 
    {
        for (int i = 0; i < flights.size(); ++i) 
        {
            if (flights[i].flightdir == NORTH && flights[i].phase == HOLDING && !flights[i].assigned)
            {
                schedulecandidates.push_back(&flights[i]);
            }
        }
    }
    else if (elapsedtime == 120) 
    {
        for (int i = 0; i < flights.size(); ++i) 
        {
            if (flights[i].flightdir == SOUTH && flights[i].phase == HOLDING && !flights[i].assigned)
            {
                schedulecandidates.push_back(&flights[i]);
            }
        }
    }
    else if (elapsedtime == 150) 
    {
        for (int i = 0; i < flights.size(); ++i) 
        {
            if (flights[i].flightdir == EAST && flights[i].phase == GATE && !flights[i].assigned)
            {
                schedulecandidates.push_back(&flights[i]);
            }
        }
    }
    else if (elapsedtime == 240) 
    {
        for (int i = 0; i < flights.size(); ++i) 
        {
            if (flights[i].flightdir == WEST && flights[i].phase == GATE && !flights[i].assigned)
            {
                schedulecandidates.push_back(&flights[i]);
            }
        }
    }

    if (!schedulecandidates.empty()) 
    {
        int numflights = 1 + (rand() % 10);
        shuffle(schedulecandidates.begin(), schedulecandidates.end(), std::default_random_engine(time(0)));

        for (int i = 0; i < min(numflights, (int)schedulecandidates.size()); ++i) 
        {
            aircraft* selected = schedulecandidates[i];
           // selected->emergency = true;
            int prob = rand() % 100;
            if (selected->flightdir == NORTH && prob < 10) 
            {
                selected->emergency = true;
                selected->priority = 4;
            }
            else if (selected->flightdir == SOUTH && prob < 5) 
            {
                selected->emergency = true;
                selected->priority = 4;
            }
            else if (selected->flightdir == EAST && prob < 15) 
            {
                selected->emergency = true;
                selected->priority = 4;
            }
            else if (selected->flightdir == WEST && prob < 20) 
            {
                selected->emergency = true;
                selected->priority = 4;
            }

            runwaytype assignedrunway;

            if (selected->emergency) 
            {
                if ((selected->flightdir == NORTH || selected->flightdir == SOUTH)) 
                {
                    if (checkemergency(QA)) 
                    {
                        assignedrunway = RWY_C;  // already one emergency in RWY_A queue
                        cout<<"EMERGENCY! Flight with flightID "<< selected->flightID <<" has been assigned to runway C."<<endl;
                    } 
                    else 
                    {
                        assignedrunway = RWY_A;
                        cout<<"EMERGENCY! Flight with flightID "<< selected->flightID <<" has been assigned to runway A."<<endl;
                    }
                }
                else if ((selected->flightdir == EAST || selected->flightdir == WEST)) 
                {
                    if (checkemergency(QB)) 
                    {
                        assignedrunway = RWY_C;  // already one emergency in RWY_B queue
                        cout<<"EMERGENCY! Flight with flightID "<< selected->flightID<<" has been assigned to runway C."<<endl;
                    }
                    else 
                    {
                        assignedrunway = RWY_B;
                        cout<<"EMERGENCY! Flight with flightID "<< selected->flightID<<" has been assigned to runway B."<<endl;
                    }
                }
            }
            
            else 
            {
                if (selected->type == CARGO)
                {
					assignedrunway = RWY_C;
				}
                else if (selected->flightdir == NORTH || selected->flightdir == SOUTH)
                {
					assignedrunway = RWY_A;
				}
                else
                {
					assignedrunway = RWY_B;
				}
            }

            assignrunway(selected, assignedrunway, rw, elapsedtime);

        }
    }
}

void startsimulation(vector<aircraft>& flights, vector<runway>& rw) 
{
    cout << "\n=== Starting 5-minute Simulation ===\n";

	//time_t starttime = time(0) -100 //for simulation to start at 100 seconds
    time_t starttime = time(0)-115;
    int elapsedtime = 0;
    int lastprinted = -1;
    int lastflightcheck = -1;

    while (elapsedtime <= 300) 
    {
        elapsedtime = static_cast<int>(time(0) - starttime);

        if (elapsedtime != lastprinted)
        {
            cout << "Time: [" << elapsedtime << "s]\n";
            lastprinted = elapsedtime;

            // check multiples and avoid duplicate in same second
            if ((elapsedtime % 120 == 0 || elapsedtime % 150 == 0 || 
                 elapsedtime % 180 == 0 || elapsedtime % 240 == 0) &&
                 elapsedtime != lastflightcheck)
            {
                pickandscheduleflights(flights, elapsedtime, rw);
                lastflightcheck = elapsedtime;
            }
        }

        for (volatile int i = 0; i < 1000000; ++i);
    }

    cout << "=== Simulation Complete ===\n";
}


string getphasename(planephase phase) 
{
    switch (phase) 
    {
        case HOLDING: 
            return "HOLDING";
        case APPROACH: 
            return "APPROACH";
        case LANDING: 
            return "LANDING";
        case TAXI: 
            return "TAXI";
        case GATE: 
            return "GATE";
        case TAKEOFF_ROLL: 
            return "TAKEOFF";
        case CLIMB: 
            return "CLIMB";
        case CRUISE: 
            return "CRUISE";
        default: 
            return "UNKNOWN";
    }
}

void displayactiveviolations(const vector<aircraft>& flights)
{
    cout << "\n===== Air Traffic Analytics Dashboard =====\n";
    
    int activeViolations = 0;

    for (int i = 0; i < flights.size(); i++)
    {
        if (flights[i].AVN)
        {
            activeViolations++;
        }
    }

    cout << "Number of Active Violations: " << activeViolations << "\n";

    if (activeViolations > 0)
    {
        cout << "Aircraft with Active Violations:\n";
        for (int i = 0; i < flights.size(); i++) 
        {
            if (flights[i].AVN) 
            {
                cout << "ID: " << flights[i].flightID
                     << " | Airline: " << flights[i].flightairlinename
                     << " | Phase: " << getphasename(flights[i].phase)
                     << " | Speed: " << flights[i].currentspeed
                     << " km/h\n";
            }
        }
    }
    else
    {
        cout << "No active violations.\n";
    }
}

// Main Function
int main()
{
	vector<airline> airlines = initairline();
	vector<runway> runways = initrunways();
	vector<directionrules> directions = initdirection();
	vector<speedlims> speedrules = initspeed();
	vector<aircraft> allaircrafts = initaircrafts();
	vector<aircraft> activeflights = initflights(allaircrafts);

	// remove all aircrafts
	allaircrafts.clear();
	allaircrafts.shrink_to_fit();

	// set up fifos for ipc
	setupfifo();

	cout << "\nAirControlX Module 1: Initialization Complete :D" << endl;
	displaydetails(airlines, runways, directions, speedrules, activeflights);

	int choice;
	do
	{
		cout << "\n\n====== AirControlX Menu ======";
		cout << "\n1. Start Arrival & Departure Simulation";
		cout << "\n2. View Active Violations Dashboard";
		cout << "\n3. Simulation using SFML";
		cout << "\n0. Exit\n";
		cout << "Enter your choice: ";
		cin >> choice;

		switch (choice)
		{
			case 1:
			{
				startsimulation(activeflights, runways);
				break;
			}
			case 2:
			{
				displayactiveviolations(activeflights);
				break;
			}
			case 3:
			{
				initphasepositions();
				std::thread simThread(startsimulation, std::ref(activeflights), std::ref(runways));
				sf::RenderWindow window(sf::VideoMode(1500, 800), "AirControlX Visual Simulation");

				sf::Font font;
				if (!font.loadFromFile("arial/ARIALBD.TTF"))
				{
					cout << "Failed to load font!lol\n";
					break;
				}

				while (window.isOpen())
				{
					sf::Event event;
					while (window.pollEvent(event))
					{
						if (event.type == sf::Event::Closed)
						{
							window.close();
						}
					}

					sf::Texture backgroundTexture;
					if (!backgroundTexture.loadFromFile("bg.png"))
					{
						std::cout << "Failed to load background image!\n";
						break;
					}

					sf::Sprite backgroundSprite;
					backgroundSprite.setTexture(backgroundTexture);
					window.clear();
					window.draw(backgroundSprite);

					sf::Text labelA, labelB, labelC;

					labelA.setFont(font);
					labelA.setString("Runway A");
					labelA.setCharacterSize(20);
					labelA.setFillColor(sf::Color::White);
					labelA.setPosition(320, 150);

					labelB.setFont(font);
					labelB.setString("Runway B");
					labelB.setCharacterSize(20);
					labelB.setFillColor(sf::Color::White);
					labelB.setPosition(320, 350);

					labelC.setFont(font);
					labelC.setString("Runway C");
					labelC.setCharacterSize(20);
					labelC.setFillColor(sf::Color::White);
					labelC.setPosition(320, 550);

					window.draw(labelA);
					window.draw(labelB);
					window.draw(labelC);

					sf::Texture arrivalNormalTexture;
					sf::Texture arrivalViolationTexture;
					sf::Texture departureNormalTexture;
					sf::Texture departureViolationTexture;

					if (!arrivalNormalTexture.loadFromFile("rejahazwhite.png") ||
						!arrivalViolationTexture.loadFromFile("rejahazred.png") ||
						!departureNormalTexture.loadFromFile("jahazwhite.png") ||
						!departureViolationTexture.loadFromFile("jahazred.png"))
					{
						std::cout << "Failed to load one or more flight textures!\n";
						break;
					}

					for (int i = 0; i < activeflights.size(); i++)
					{
						aircraft flight = activeflights[i];
						if (flight.completed)
						{
							continue;
						}

						sf::Texture* selectedTexture;
						bool isArrival = (flight.flightdir == NORTH || flight.flightdir == SOUTH);

						if (isArrival)
						{
							selectedTexture = flight.AVN ? &arrivalViolationTexture : &arrivalNormalTexture;
						}
						else
						{
							selectedTexture = flight.AVN ? &departureViolationTexture : &departureNormalTexture;
						}

						sf::Sprite sprite;
						sprite.setTexture(*selectedTexture);
						sprite.setOrigin(sprite.getLocalBounds().width / 2, sprite.getLocalBounds().height / 2);
						sprite.setPosition(flight.position.x + 15, flight.position.y + 4);
						sprite.setScale(1, 1);
						window.draw(sprite);

						sf::Text flightIDLabel;
						flightIDLabel.setFont(font);
						flightIDLabel.setString(flight.flightID);
						flightIDLabel.setCharacterSize(20);
						flightIDLabel.setFillColor(sf::Color::Black);
						flightIDLabel.setPosition(flight.position.x, flight.position.y - 40);
						window.draw(flightIDLabel);

						sf::Text phaseLabel;
						phaseLabel.setFont(font);
						phaseLabel.setString(getphasename(flight.phase));
						phaseLabel.setCharacterSize(18);
						phaseLabel.setFillColor(sf::Color::Yellow);
						phaseLabel.setPosition(flight.position.x, flight.position.y + 40);
						window.draw(phaseLabel);
					}

					std::queue<aircraft*> queueA1, queueB1, queueC1;
					priority_queue<aircraft*, vector<aircraft*>, compareflightpriority> tempA = QA;
					priority_queue<aircraft*, vector<aircraft*>, compareflightpriority> tempB = QB;
					priority_queue<aircraft*, vector<aircraft*>, compareflightpriority> tempC = QC;

					while (!tempA.empty()) { queueA1.push(tempA.top()); tempA.pop(); }
					while (!tempB.empty()) { queueB1.push(tempB.top()); tempB.pop(); }
					while (!tempC.empty()) { queueC1.push(tempC.top()); tempC.pop(); }

					float spacing = 50.0f;
					float baseX = 1000.0f;

					int index = 0;
					while (!queueA1.empty())
					{
						aircraft* f = queueA1.front(); queueA1.pop();
						sf::Sprite sprite;
						sprite.setTexture(f->AVN ? arrivalViolationTexture : arrivalNormalTexture);
						sprite.setPosition(baseX + spacing * index, 265);
						sprite.setScale(0.8f, 0.8f);
						window.draw(sprite);

						sf::Text id;
						id.setFont(font);
						id.setString(f->flightID);
						id.setCharacterSize(14);
						id.setFillColor(sf::Color::Black);
						id.setPosition(baseX + spacing * index, 280);
						window.draw(id);

						index++;
					}

					index = 0;
					while (!queueB1.empty())
					{
						aircraft* f = queueB1.front(); queueB1.pop();
						sf::Sprite sprite;
						sprite.setTexture(f->AVN ? departureViolationTexture : departureNormalTexture);
						sprite.setPosition(baseX + spacing * index, 465);
						sprite.setScale(0.8f, 0.8f);
						window.draw(sprite);

						sf::Text id;
						id.setFont(font);
						id.setString(f->flightID);
						id.setCharacterSize(14);
						id.setFillColor(sf::Color::Black);
						id.setPosition(baseX + spacing * index, 480);
						window.draw(id);

						index++;
					}

					index = 0;
					while (!queueC1.empty())
					{
						aircraft* f = queueC1.front(); queueC1.pop();
						sf::Sprite sprite;
						bool isArrival = (f->flightdir == NORTH || f->flightdir == SOUTH);
						sprite.setTexture(f->AVN ? (isArrival ? arrivalViolationTexture : departureViolationTexture) : (isArrival ? arrivalNormalTexture : departureNormalTexture));
						sprite.setPosition(baseX + spacing * index, 665);
						sprite.setScale(0.8f, 0.8f);
						window.draw(sprite);

						sf::Text id;
						id.setFont(font);
						id.setString(f->flightID);
						id.setCharacterSize(14);
						id.setFillColor(sf::Color::Black);
						id.setPosition(baseX + spacing * index, 680);
						window.draw(id);

						index++;
					}

					window.display();
				}

				simThread.join();
				break;
			}
			case 0:
			{
				cout << "Exiting AirControlX...\n";
				break;
			}
			default:
			{
				cout << "Invalid Choice. Try Again.\n";
			}
		}
	}
	while (choice != 0);

	return 0;
}
