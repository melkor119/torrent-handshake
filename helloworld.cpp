#include "torrent.h"


Logger* Logger::instanceptr = new Logger();


int fakemain()
{
	Torrent a;
	a.UpdateAllTrackers();


	return 0;

}

int main()
{
	try
	{
		fakemain();
		return 0;
	}


	catch (const Exception& e)
	{
		std::cout << "Caught: " << e.what() << std::endl;
		return 1;
	}



}
