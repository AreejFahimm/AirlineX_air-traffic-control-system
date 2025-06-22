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
            if (flighttype == "Commercial") 
            {
                amtfined = 500000;
            }
            
            else if (flighttype == "Cargo") 
            {
                amtfined = 700000;
            }
            else 
            {
                amtfined = 600000; // default
            } 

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


atomic<bool> exitbool(false);

void inputchecker() 
{
        string input;
        while (true) 
        {
            getline(cin, input);
            if (input == "0") 
            {
                exitbool = true;
                break;
            }
        }
}
    
int main() 
{
    cout << "\n=====Welcome to AirControlX AVN Checker.=====\n";
    const char* fifoPath = "/tmp/avnfifo";
    mkfifo(fifoPath, 0666);

    int fd = open(fifoPath, O_RDONLY | O_NONBLOCK);
    if (fd == -1) 
    {
        perror("open");
        return 1;
    }

    cout << "Reading from fifo... press 0 and enter to exit.\n";

    thread checkinputasthread(inputchecker);  // start input listener

    string input;
    while (!exitbool) 
    {
        char buffer[1024];
        ssize_t bytesread = read(fd, buffer, sizeof(buffer) - 1);

        if (bytesread > 0) 
        {
            buffer[bytesread] = '\0';
            stringstream ss(buffer);

            string avnID, airlinename, flightID, flighttype;
            float recordedspeed, speedlimit;
            string issuedatetime, fineduedate;
            float amtfined;
            string paymentstatus;

            string speedstr, limitstr, finestr;

            getline(ss, avnID, '|');
            getline(ss, airlinename, '|');
            getline(ss, flightID, '|');
            getline(ss, flighttype, '|');
            getline(ss, speedstr, '|');
            getline(ss, limitstr, '|');
            recordedspeed = stof(speedstr);
            speedlimit = stof(limitstr);
            getline(ss, issuedatetime, '|');
            getline(ss, fineduedate, '|');
            getline(ss, finestr, '|');
            amtfined = stof(finestr);
            getline(ss, paymentstatus);

            AVN avn(airlinename, flightID, flighttype, recordedspeed, speedlimit);
            avn.avnID = avnID;
            avn.issuedatetime = issuedatetime;
            avn.fineduedate = fineduedate;
            avn.amtfined = amtfined;
            avn.paymentstatus = paymentstatus;

            avn.display();
        }

        usleep(500000); // 0.5s delay to avoid busy waiting
    }

    close(fd);

    // safely join the input thread before exiting
    if (checkinputasthread.joinable()) 
    {
        checkinputasthread.join();
    }

    return 0;
}

    