#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include<iomanip>
#include <thread>
#include <atomic>

using namespace std;

class AVN {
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
    
        AVN(string airline, string flightNum, string type, float speed, float limit) {
            airlinename = airline;
            flightID = flightNum;
            flighttype = type;
            recordedspeed = speed;
            speedlimit = limit;
            paymentstatus = "unpaid";
            generateAVNdetails();
            calcfineamt();
        }
    
        void generateAVNdetails() {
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
    
        void calcfineamt() {
            if (flighttype == "Commercial") amtfined = 500000;
            else if (flighttype == "Cargo") amtfined = 700000;
            else amtfined = 600000; // default
            amtfined += amtfined * 0.15; // 15% service fee
        }
    
        void markaspaid() {
            paymentstatus = "paid";
        }
    
        bool checkoverdue()  
        {
            time_t now = time(0);
            tm *ltm = localtime(&now);
            char buffer[11];
            strftime(buffer, sizeof(buffer), "%Y-%m-%d", ltm);
            return string(buffer) > fineduedate && paymentstatus == "unpaid";
        }
    
        void display() const
        {
            cout << "AVN ID: " << avnID << endl;
            cout << "Airline: " << airlinename << ", Flight #: " << flightID << endl;
            cout << "Aircraft: " << flighttype << ", Speed: " << recordedspeed << "/" << speedlimit << endl;
            cout << "Issued: " << issuedatetime << ", Due: " << fineduedate << endl;
            cout << "Fine: PKR " << fixed << setprecision(2) << amtfined << ", Payment: " << paymentstatus << endl << endl;
        }
    };

class AVNHistory
{
    public:
        vector<AVN> records;
    
    public:
        void addAVN(const AVN& newAVN)
        {
            records.push_back(newAVN);
        }
    
        void displayhistory() const
        {
            for (int i = 0; i < records.size(); i++)
            {
                records[i].display();
            }
        }
    
        AVN* findbyAVNID(const string& id)
        {
            for (int i = 0; i < records.size(); i++)
            {
                if (records[i].avnID == id)
                {
                    return &records[i];
                }
            }
            return nullptr;
        }
    
        void markaspaid(const string& avnID)
        {
            for (int i = 0; i < records.size(); i++)
            {
                if (records[i].avnID == avnID)
                {
                    if (records[i].paymentstatus == "paid")
                    {
                        cout << "AVN already paid.\n";
                        return;
                    }
                    records[i].markaspaid();
                    cout << "Payment marked as PAID for AVN ID: " << avnID << endl;
                    return;
                }
            }
            cout << "AVN ID not found.\n";
        }
    
        void displaybyaircraftandissuedate(const string& aircraftID, const string& issuedDate) const
        {
            for (int i = 0; i < records.size(); i++)
            {
                if (records[i].flightID == aircraftID && records[i].issuedatetime == issuedDate)
                {
                    records[i].display();
                    return;
                }
            }
            cout << "No AVN record found for given credentials.\n";
        }
    
        AVN* findAVN(const string& avnID)
        {
            for (int i = 0; i < records.size(); i++)
            {
                if (records[i].avnID == avnID)
                {
                    return &records[i];
                }
            }
            return nullptr;
        }
};

AVNHistory history;
atomic<bool> exitbool(false);

void StripePayment() 
{
    while (true) 
    {
        cout << "\n====== StripePay Portal ======\n";
        cout << "1. Pay AVN Challan\n";
        cout << "0. Exit StripePay\n";
        cout << "Enter your choice: ";
        int choice;
        cin >> choice;

        if (choice == 0) 
        {
            break;
        }

        else if (choice == 1) 
        {
            string avnID; 
            float amount;

            cout << "Enter AVN ID: ";
            cin >> avnID;
            cout << "Enter Amount Paid (PKR): ";
            cin >> amount;

            AVN* avn = history.findAVN(avnID);
            if (!avn) 
            {
                cout << "AVN not found.\n";
                continue;
            }

            if (avn->paymentstatus == "paid") 
            {
                cout << "AVN already paid.\n";
                continue;
            }

            tm due_tm = {};
            istringstream ss(avn->fineduedate);
            ss >> get_time(&due_tm, "%Y-%m-%d");

            time_t now = time(0);
            tm *now_tm = localtime(&now);

            // convert to time
            time_t due_time = mktime(&due_tm);
            double seconds_diff = difftime(now, due_time);

            // check if overdue
            if (seconds_diff > 0 && avn->paymentstatus == "unpaid") 
            {
                int daysOverdue = seconds_diff / (60 * 60 * 24);
                float extraFine = daysOverdue * 10000; //adding additional 10k penalty per day overdue
                avn->amtfined += extraFine;

                cout << "AVN is overdue by " << daysOverdue << " days.\n";
                cout << "New fine amount with late fee: PKR " << fixed << setprecision(2) << avn->amtfined << "\n";
            }


            if (amount < avn->amtfined) 
            {
                cout << "Insufficient payment. Required: PKR " << avn->amtfined << "\n";
                continue;
            }

            cout << "Processing Payment...\n";
            sleep(2);
            history.markaspaid(avnID);
        } 

        else 
        {
            cout << "Invalid option. Try again.\n";
        }
    }
}

void AirlinePortal() 
{
    string aircraftID, issueTime;
    cout << "====== Airline Portal Login ======\n";
    cout << "Enter Aircraft ID: ";
    cin >> aircraftID;
    cout << "Enter AVN Issue DateTime (yyyymmddHHMMSS): ";
    cin >> issueTime;

    bool exactMatchFound = false;
    bool aircraftAVNsFound = false;

    cout << "\n--- Active & Historical AVNs for Aircraft ID: " << aircraftID << " ---\n";
    history.displaybyaircraftandissuedate(aircraftID,issueTime);
}

void avnhistoryfiforeader() 
{
    const char* fifoPath = "/tmp/avnhistoryfifo";
    mkfifo(fifoPath, 0666);

    int fd = open(fifoPath, O_RDONLY | O_NONBLOCK);
    if (fd == -1) 
    {
        perror("open");
        return;
    }

    while (!exitbool) 
    {
        char buffer[1024];
        ssize_t bytesRead = read(fd, buffer, sizeof(buffer) - 1);

        if (bytesRead > 0) 
        {
            buffer[bytesRead] = '\0';
            stringstream ss(buffer);

            string avnID, airlinename, flightID, flighttype;
            float recordedspeed, speedlimit;
            string issuedatetime, fineduedate;
            float amtfined;
            string paymentstatus;

            string speedStr, limitStr, fineStr;

            getline(ss, avnID, '|');
            getline(ss, airlinename, '|');
            getline(ss, flightID, '|');
            getline(ss, flighttype, '|');
            getline(ss, speedStr, '|');
            getline(ss, limitStr, '|');
            recordedspeed = stof(speedStr);
            speedlimit = stof(limitStr);
            getline(ss, issuedatetime, '|');
            getline(ss, fineduedate, '|');
            getline(ss, fineStr, '|');
            amtfined = stof(fineStr);
            getline(ss, paymentstatus);

            AVN avn(airlinename, flightID, flighttype, recordedspeed, speedlimit);
            avn.avnID = avnID;
            avn.issuedatetime = issuedatetime;
            avn.fineduedate = fineduedate;
            avn.amtfined = amtfined;
            avn.paymentstatus = paymentstatus;

            history.addAVN(avn);
        }

        usleep(500000); // 0.5s
    }

    close(fd);
}

int main() 
{
	AirlinePortal();
	thread fifoReader(avnhistoryfiforeader);

	int option;
	while (!exitbool) 
	{
		cout << "\n=========== Airline Control Panel ===========\n";
		cout << "1. Display AVN History\n";
		cout << "2. Display Unpaid AVNs\n";
		cout << "3. Display Paid AVNs\n";
		cout << "4. Display Overdue AVNs\n";
		cout << "5. Display All AVNs for a Specific Flight ID\n";
		cout << "6. Open StripePay Portal\n";
		cout << "0. Exit\n";
		cout << "Enter your choice: ";
		cin >> option;

		switch (option) 
		{
			case 1:
			{
				history.displayhistory();
				break;
			}
			case 2:
			{
				bool found = false;
				for (int i = 0; i < history.records.size(); i++) 
				{
					if (history.records[i].paymentstatus == "unpaid") 
					{
						history.records[i].display();
						found = true;
					}
				}
				if (!found) 
				{
					cout << "No unpaid AVNs.\n";
				}
				break;
			}
			case 3:
			{
				bool found = false;
				for (int i = 0; i < history.records.size(); i++) 
				{
					if (history.records[i].paymentstatus == "paid") 
					{
						history.records[i].display();
						found = true;
					}
				}
				if (!found) 
				{
					cout << "No paid AVNs.\n";
				}
				break;
			}
			case 4:
			{
				bool found = false;
				for (int i = 0; i < history.records.size(); i++) 
				{
					if (history.records[i].checkoverdue()) 
					{
						history.records[i].display();
						found = true;
					}
				}
				if (!found) 
				{
					cout << "No overdue AVNs.\n";
				}
				break;
			}
			case 5:
			{
				string id;
				cout << "Enter Flight ID to search: ";
				cin >> id;

				bool found = false;
				for (int i = 0; i < history.records.size(); i++) 
				{
					if (history.records[i].flightID == id) 
					{
						history.records[i].display();
						found = true;
					}
				}
				if (!found) 
				{
					cout << "No AVNs found for flight ID " << id << ".\n";
				}
				break;
			}
			case 6:
			{
				StripePayment();
				break;
			}
			case 0:
			{
				exitbool = true;
				break;
			}
			default:
			{
				cout << "Invalid option. Try again.\n";
			}
		}
	}

	if (fifoReader.joinable()) 
	{
		fifoReader.join();
	}

	cout << "Exiting AirControlX. Goodbye!\n";
	return 0;
}
