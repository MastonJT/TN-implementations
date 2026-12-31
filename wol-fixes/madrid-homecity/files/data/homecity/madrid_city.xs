// The streets of Madrid: the trams on their rails, the broughams and the hansom, and the people who let them pass.
// Written by a tool; do not edit the numbers by hand. Every vehicle stands at the middle of the city and its clips carry it along
// the streets, so that it goes round the bends instead of straight from point to point. The clips follow one timetable of
// 300 seconds, which repeats: no vehicle meets another. This script starts each clip when its time comes.
//   what, lasts: the clips of the timetable, vehicle after vehicle, and their seconds (0: until the next round); begins: the second of the round each one begins; firstOf: a vehicle's
//   first clip when the city opens; loopOf: the first one of its round; tickOf: when its first round begins, in seconds.
//   The clock of the scripts stands still in a home city, and showing or hiding a unit empties its queue, so the time is kept by
//   units that nobody sees and that only wait: one for the clips of each vehicle and one for its rounds. A round begins while the
//   vehicle is out of sight, so that what is lost from clip to clip never adds up.
//   nose, tail: where the vehicle is at each second of the round, for the walkers. y of the nose: the side with room to step to (0 both,
//   1 left, 2 right, 3 none), -1 when it is not on the streets. y of the tail: how far the coupling between the car and its horses is from
//   the straight line tail - nose, to its left (+) or right (-): the tram stands at the palace with its horses already in the bend.
//   longOf: from the tail to the coupling.
extern const int cWaits = 13;                 // what hcUnitGetActionType says of a unit that waits
int gTicker = -1;                             // waits a quarter of a second, again and again
bool gTicking = false;
float gNow = 0.0;                             // the second of the round: put right whenever a clip starts
float gAge = 0.0;                             // seconds since the city opened, for the walkers
bool gModern = false;
bool gCab = false;
int gWires = -1;                              // the electric tram's poles and wires: seen only with it
int gLook = 0;                                // the vehicle to look at now
float begins_0(int i = 0)
{
   if (i == 0) return(0.00);
   if (i == 1) return(54.05);
   if (i == 2) return(111.15);
   if (i == 3) return(180.30);
   if (i == 4) return(204.25);
   if (i == 5) return(212.85);
   if (i == 6) return(247.95);
   if (i == 7) return(54.05);
   if (i == 8) return(111.15);
   if (i == 9) return(180.30);
   if (i == 10) return(204.25);
   if (i == 11) return(212.85);
   if (i == 12) return(247.95);
   if (i == 13) return(0.00);
   if (i == 14) return(1.85);
   if (i == 15) return(14.45);
   if (i == 16) return(70.15);
   if (i == 17) return(111.05);
   if (i == 18) return(165.70);
   if (i == 19) return(170.30);
   return(0.0);
}
float begins_1(int i = 0)
{
   if (i == 20) return(195.05);
   if (i == 21) return(204.60);
   if (i == 22) return(241.40);
   if (i == 23) return(253.30);
   if (i == 24) return(1.85);
   if (i == 25) return(14.45);
   if (i == 26) return(70.15);
   if (i == 27) return(0.00);
   if (i == 28) return(1.45);
   if (i == 29) return(13.05);
   if (i == 30) return(62.70);
   if (i == 31) return(114.05);
   if (i == 32) return(168.70);
   if (i == 33) return(255.55);
   if (i == 34) return(1.45);
   if (i == 35) return(13.05);
   if (i == 36) return(62.70);
   if (i == 37) return(114.05);
   if (i == 38) return(168.70);
   if (i == 39) return(0.00);
   return(0.0);
}
float begins_2(int i = 0)
{
   if (i == 40) return(1.00);
   if (i == 41) return(28.20);
   if (i == 42) return(56.55);
   if (i == 43) return(113.65);
   if (i == 44) return(141.30);
   if (i == 45) return(162.40);
   if (i == 46) return(170.95);
   if (i == 47) return(254.15);
   if (i == 48) return(261.55);
   if (i == 49) return(293.45);
   if (i == 50) return(1.00);
   if (i == 51) return(28.20);
   if (i == 52) return(0.00);
   if (i == 53) return(2.95);
   if (i == 54) return(37.05);
   if (i == 55) return(68.75);
   if (i == 56) return(78.30);
   if (i == 57) return(108.15);
   if (i == 58) return(248.30);
   if (i == 59) return(2.95);
   return(0.0);
}
float begins_3(int i = 0)
{
   if (i == 60) return(37.05);
   if (i == 61) return(68.75);
   if (i == 62) return(78.30);
   if (i == 63) return(108.15);
   if (i == 64) return(0.00);
   if (i == 65) return(30.90);
   if (i == 66) return(39.50);
   if (i == 67) return(97.50);
   if (i == 68) return(116.80);
   if (i == 69) return(134.15);
   if (i == 70) return(142.75);
   if (i == 71) return(180.90);
   if (i == 72) return(189.50);
   if (i == 73) return(247.50);
   if (i == 74) return(266.80);
   if (i == 75) return(284.15);
   if (i == 76) return(292.75);
   if (i == 77) return(30.90);
   if (i == 78) return(39.50);
   if (i == 79) return(97.50);
   return(0.0);
}
float begins_4(int i = 0)
{
   if (i == 80) return(116.80);
   if (i == 81) return(134.15);
   if (i == 82) return(142.75);
   if (i == 83) return(180.90);
   if (i == 84) return(189.50);
   if (i == 85) return(247.50);
   return(0.0);
}
float begins(int i = 0)
{
   if (i < 20) return(begins_0(i));
   if (i < 40) return(begins_1(i));
   if (i < 60) return(begins_2(i));
   if (i < 80) return(begins_3(i));
   if (i < 100) return(begins_4(i));
   return(0.0);
}
float lasts_0(int i = 0)
{
   if (i == 0) return(54.05);
   if (i == 1) return(57.10);
   if (i == 2) return(69.15);
   if (i == 3) return(23.95);
   if (i == 4) return(8.60);
   if (i == 5) return(35.10);
   if (i == 6) return(0.00);
   if (i == 7) return(57.10);
   if (i == 8) return(69.15);
   if (i == 9) return(23.95);
   if (i == 10) return(8.60);
   if (i == 11) return(35.10);
   if (i == 12) return(0.00);
   if (i == 13) return(1.85);
   if (i == 14) return(12.60);
   if (i == 15) return(55.70);
   if (i == 16) return(0.00);
   if (i == 17) return(54.65);
   if (i == 18) return(4.60);
   if (i == 19) return(24.75);
   return(0.0);
}
float lasts_1(int i = 0)
{
   if (i == 20) return(9.55);
   if (i == 21) return(36.80);
   if (i == 22) return(11.90);
   if (i == 23) return(48.55);
   if (i == 24) return(12.60);
   if (i == 25) return(55.70);
   if (i == 26) return(0.00);
   if (i == 27) return(1.45);
   if (i == 28) return(11.60);
   if (i == 29) return(49.65);
   if (i == 30) return(51.35);
   if (i == 31) return(54.65);
   if (i == 32) return(0.00);
   if (i == 33) return(45.90);
   if (i == 34) return(11.60);
   if (i == 35) return(49.65);
   if (i == 36) return(51.35);
   if (i == 37) return(54.65);
   if (i == 38) return(0.00);
   if (i == 39) return(1.00);
   return(0.0);
}
float lasts_2(int i = 0)
{
   if (i == 40) return(27.20);
   if (i == 41) return(0.00);
   if (i == 42) return(57.10);
   if (i == 43) return(27.65);
   if (i == 44) return(21.10);
   if (i == 45) return(8.55);
   if (i == 46) return(83.20);
   if (i == 47) return(7.40);
   if (i == 48) return(31.90);
   if (i == 49) return(7.55);
   if (i == 50) return(27.20);
   if (i == 51) return(0.00);
   if (i == 52) return(2.95);
   if (i == 53) return(34.10);
   if (i == 54) return(31.70);
   if (i == 55) return(9.55);
   if (i == 56) return(29.85);
   if (i == 57) return(0.00);
   if (i == 58) return(54.65);
   if (i == 59) return(34.10);
   return(0.0);
}
float lasts_3(int i = 0)
{
   if (i == 60) return(31.70);
   if (i == 61) return(9.55);
   if (i == 62) return(29.85);
   if (i == 63) return(0.00);
   if (i == 64) return(30.90);
   if (i == 65) return(8.60);
   if (i == 66) return(58.00);
   if (i == 67) return(19.30);
   if (i == 68) return(17.35);
   if (i == 69) return(8.60);
   if (i == 70) return(38.15);
   if (i == 71) return(8.60);
   if (i == 72) return(58.00);
   if (i == 73) return(0.00);
   if (i == 74) return(17.35);
   if (i == 75) return(8.60);
   if (i == 76) return(38.15);
   if (i == 77) return(8.60);
   if (i == 78) return(58.00);
   if (i == 79) return(19.30);
   return(0.0);
}
float lasts_4(int i = 0)
{
   if (i == 80) return(17.35);
   if (i == 81) return(8.60);
   if (i == 82) return(38.15);
   if (i == 83) return(8.60);
   if (i == 84) return(58.00);
   if (i == 85) return(0.00);
   return(0.0);
}
float lasts(int i = 0)
{
   if (i < 20) return(lasts_0(i));
   if (i < 40) return(lasts_1(i));
   if (i < 60) return(lasts_2(i));
   if (i < 80) return(lasts_3(i));
   if (i < 100) return(lasts_4(i));
   return(0.0);
}
string what_0(int i = 0)
{
   if (i == 0) return("Stand2");
   if (i == 1) return("Go3");
   if (i == 2) return("Stand3");
   if (i == 3) return("Go1");
   if (i == 4) return("Stand1");
   if (i == 5) return("Go2");
   if (i == 6) return("Stand2");
   if (i == 7) return("Go3");
   if (i == 8) return("Stand3");
   if (i == 9) return("Go1");
   if (i == 10) return("Stand1");
   if (i == 11) return("Go2");
   if (i == 12) return("Stand2");
   if (i == 13) return("Go6");
   if (i == 14) return("Stand3");
   if (i == 15) return("Go4");
   if (i == 16) return("Stand4");
   if (i == 17) return("Go5");
   if (i == 18) return("Stand5");
   if (i == 19) return("Go1");
   return("");
}
string what_1(int i = 0)
{
   if (i == 20) return("Stand1");
   if (i == 21) return("Go2");
   if (i == 22) return("Stand2");
   if (i == 23) return("Go3");
   if (i == 24) return("Stand3");
   if (i == 25) return("Go4");
   if (i == 26) return("Stand4");
   if (i == 27) return("Go4");
   if (i == 28) return("Stand1");
   if (i == 29) return("Go2");
   if (i == 30) return("Stand2");
   if (i == 31) return("Go3");
   if (i == 32) return("Stand3");
   if (i == 33) return("Go1");
   if (i == 34) return("Stand1");
   if (i == 35) return("Go2");
   if (i == 36) return("Stand2");
   if (i == 37) return("Go3");
   if (i == 38) return("Stand3");
   if (i == 39) return("Stand3");
   return("");
}
string what_2(int i = 0)
{
   if (i == 40) return("Go4");
   if (i == 41) return("Stand4");
   if (i == 42) return("Go5");
   if (i == 43) return("Stand5");
   if (i == 44) return("Go1");
   if (i == 45) return("Stand1");
   if (i == 46) return("Go2");
   if (i == 47) return("Stand2");
   if (i == 48) return("Go3");
   if (i == 49) return("Stand3");
   if (i == 50) return("Go4");
   if (i == 51) return("Stand4");
   if (i == 52) return("Go4");
   if (i == 53) return("Stand1");
   if (i == 54) return("Go2");
   if (i == 55) return("Stand2");
   if (i == 56) return("Go3");
   if (i == 57) return("Stand3");
   if (i == 58) return("Go1");
   if (i == 59) return("Stand1");
   return("");
}
string what_3(int i = 0)
{
   if (i == 60) return("Go2");
   if (i == 61) return("Stand2");
   if (i == 62) return("Go3");
   if (i == 63) return("Stand3");
   if (i == 64) return("Go4");
   if (i == 65) return("Stand2");
   if (i == 66) return("Go3");
   if (i == 67) return("Stand3");
   if (i == 68) return("Go1");
   if (i == 69) return("Stand1");
   if (i == 70) return("Go2");
   if (i == 71) return("Stand2");
   if (i == 72) return("Go3");
   if (i == 73) return("Stand3");
   if (i == 74) return("Go1");
   if (i == 75) return("Stand1");
   if (i == 76) return("Go2");
   if (i == 77) return("Stand2");
   if (i == 78) return("Go3");
   if (i == 79) return("Stand3");
   return("");
}
string what_4(int i = 0)
{
   if (i == 80) return("Go1");
   if (i == 81) return("Stand1");
   if (i == 82) return("Go2");
   if (i == 83) return("Stand2");
   if (i == 84) return("Go3");
   if (i == 85) return("Stand3");
   return("");
}
string what(int i = 0)
{
   if (i < 20) return(what_0(i));
   if (i < 40) return(what_1(i));
   if (i < 60) return(what_2(i));
   if (i < 80) return(what_3(i));
   if (i < 100) return(what_4(i));
   return("");
}
int firstOf(int i = 0)
{
   if (i == 0) return(0);
   if (i == 1) return(13);
   if (i == 2) return(27);
   if (i == 3) return(39);
   if (i == 4) return(52);
   if (i == 5) return(64);
   return(0);
}
int loopOf(int i = 0)
{
   if (i == 0) return(7);
   if (i == 1) return(17);
   if (i == 2) return(33);
   if (i == 3) return(42);
   if (i == 4) return(58);
   if (i == 5) return(74);
   return(0);
}
float tickOf(int i = 0)
{
   if (i == 0) return(354.05);
   if (i == 1) return(111.05);
   if (i == 2) return(255.55);
   if (i == 3) return(56.55);
   if (i == 4) return(248.30);
   if (i == 5) return(266.80);
   return(0.0);
}
int vehicleOf(int i = 0)
{
   if (i == 0) return(0);
   if (i == 1) return(1);
   if (i == 2) return(2);
   if (i == 3) return(3);
   if (i == 4) return(4);
   if (i == 5) return(5);
   if (i == 6) return(5);
   return(0);
}
int gUnit0 = -1;
int gUnit1 = -1;
int gUnit2 = -1;
int gUnit3 = -1;
int gUnit4 = -1;
int gUnit5 = -1;
int gUnit6 = -1;
int getUnit(int i = 0)
{
   if (i == 0) return(gUnit0);
   if (i == 1) return(gUnit1);
   if (i == 2) return(gUnit2);
   if (i == 3) return(gUnit3);
   if (i == 4) return(gUnit4);
   if (i == 5) return(gUnit5);
   if (i == 6) return(gUnit6);
   return(-1);
}
void setUnit(int i = 0, int v = -1)
{
   if (i == 0) gUnit0 = v;
   if (i == 1) gUnit1 = v;
   if (i == 2) gUnit2 = v;
   if (i == 3) gUnit3 = v;
   if (i == 4) gUnit4 = v;
   if (i == 5) gUnit5 = v;
   if (i == 6) gUnit6 = v;
}
int gKeeper0 = -1;
int gKeeper1 = -1;
int gKeeper2 = -1;
int gKeeper3 = -1;
int gKeeper4 = -1;
int gKeeper5 = -1;
int getKeeper(int i = 0)
{
   if (i == 0) return(gKeeper0);
   if (i == 1) return(gKeeper1);
   if (i == 2) return(gKeeper2);
   if (i == 3) return(gKeeper3);
   if (i == 4) return(gKeeper4);
   if (i == 5) return(gKeeper5);
   return(-1);
}
void setKeeper(int i = 0, int v = -1)
{
   if (i == 0) gKeeper0 = v;
   if (i == 1) gKeeper1 = v;
   if (i == 2) gKeeper2 = v;
   if (i == 3) gKeeper3 = v;
   if (i == 4) gKeeper4 = v;
   if (i == 5) gKeeper5 = v;
}
int gRound0 = -1;
int gRound1 = -1;
int gRound2 = -1;
int gRound3 = -1;
int gRound4 = -1;
int gRound5 = -1;
int getRound(int i = 0)
{
   if (i == 0) return(gRound0);
   if (i == 1) return(gRound1);
   if (i == 2) return(gRound2);
   if (i == 3) return(gRound3);
   if (i == 4) return(gRound4);
   if (i == 5) return(gRound5);
   return(-1);
}
void setRound(int i = 0, int v = -1)
{
   if (i == 0) gRound0 = v;
   if (i == 1) gRound1 = v;
   if (i == 2) gRound2 = v;
   if (i == 3) gRound3 = v;
   if (i == 4) gRound4 = v;
   if (i == 5) gRound5 = v;
}
int gStep0 = 0;
int gStep1 = 13;
int gStep2 = 27;
int gStep3 = 39;
int gStep4 = 52;
int gStep5 = 64;
int getStep(int i = 0)
{
   if (i == 0) return(gStep0);
   if (i == 1) return(gStep1);
   if (i == 2) return(gStep2);
   if (i == 3) return(gStep3);
   if (i == 4) return(gStep4);
   if (i == 5) return(gStep5);
   return(0);
}
void setStep(int i = 0, int v = 0)
{
   if (i == 0) gStep0 = v;
   if (i == 1) gStep1 = v;
   if (i == 2) gStep2 = v;
   if (i == 3) gStep3 = v;
   if (i == 4) gStep4 = v;
   if (i == 5) gStep5 = v;
}
int gBusy0 = 0;
int gBusy1 = 0;
int gBusy2 = 0;
int gBusy3 = 0;
int gBusy4 = 0;
int gBusy5 = 0;
int getBusy(int i = 0)
{
   if (i == 0) return(gBusy0);
   if (i == 1) return(gBusy1);
   if (i == 2) return(gBusy2);
   if (i == 3) return(gBusy3);
   if (i == 4) return(gBusy4);
   if (i == 5) return(gBusy5);
   return(0);
}
void setBusy(int i = 0, int v = 0)
{
   if (i == 0) gBusy0 = v;
   if (i == 1) gBusy1 = v;
   if (i == 2) gBusy2 = v;
   if (i == 3) gBusy3 = v;
   if (i == 4) gBusy4 = v;
   if (i == 5) gBusy5 = v;
}
int gTurning0 = 0;
int gTurning1 = 0;
int gTurning2 = 0;
int gTurning3 = 0;
int gTurning4 = 0;
int gTurning5 = 0;
int getTurning(int i = 0)
{
   if (i == 0) return(gTurning0);
   if (i == 1) return(gTurning1);
   if (i == 2) return(gTurning2);
   if (i == 3) return(gTurning3);
   if (i == 4) return(gTurning4);
   if (i == 5) return(gTurning5);
   return(0);
}
void setTurning(int i = 0, int v = 0)
{
   if (i == 0) gTurning0 = v;
   if (i == 1) gTurning1 = v;
   if (i == 2) gTurning2 = v;
   if (i == 3) gTurning3 = v;
   if (i == 4) gTurning4 = v;
   if (i == 5) gTurning5 = v;
}
float roomOf(int i = 0)
{
   if (i == 0) return(0.92);
   if (i == 1) return(0.92);
   if (i == 2) return(0.92);
   if (i == 3) return(0.92);
   if (i == 4) return(0.92);
   if (i == 5) return(1.23);
   return(1.0);
}
float longOf(int i = 0)
{
   if (i == 0) return(2.65);
   if (i == 1) return(2.65);
   if (i == 2) return(2.65);
   if (i == 3) return(2.65);
   if (i == 4) return(0.86);
   if (i == 5) return(6.24);
   return(1.0);
}
string walkers(int i = 0)
{
   if (i == 0) return("citizen");
   if (i == 1) return("citizenbusy");
   if (i == 2) return("sweeper");
   if (i == 3) return("drunk");
   if (i == 4) return("shipmentUnit");
   return("");
}
float gAside0 = 0.0;
float gAside1 = 0.0;
float gAside2 = 0.0;
float gAside3 = 0.0;
float gAside4 = 0.0;
float gAside5 = 0.0;
float gAside6 = 0.0;
float gAside7 = 0.0;
float gAside8 = 0.0;
float gAside9 = 0.0;
float gAside10 = 0.0;
float gAside11 = 0.0;
float gAside12 = 0.0;
float gAside13 = 0.0;
float gAside14 = 0.0;
float gAside15 = 0.0;
float gAside16 = 0.0;
float gAside17 = 0.0;
float gAside18 = 0.0;
float gAside19 = 0.0;
float gAside20 = 0.0;
float gAside21 = 0.0;
float gAside22 = 0.0;
float gAside23 = 0.0;
float gAside24 = 0.0;
float gAside25 = 0.0;
float gAside26 = 0.0;
float gAside27 = 0.0;
float gAside28 = 0.0;
float gAside29 = 0.0;
float gAside30 = 0.0;
float gAside31 = 0.0;
float gAside32 = 0.0;
float gAside33 = 0.0;
float gAside34 = 0.0;
float gAside35 = 0.0;
float gAside36 = 0.0;
float gAside37 = 0.0;
float gAside38 = 0.0;
float gAside39 = 0.0;
float gAside40 = 0.0;
float gAside41 = 0.0;
float gAside42 = 0.0;
float gAside43 = 0.0;
float gAside44 = 0.0;
float gAside45 = 0.0;
float gAside46 = 0.0;
float gAside47 = 0.0;
float gAside48 = 0.0;
float gAside49 = 0.0;
float gAside50 = 0.0;
float gAside51 = 0.0;
float gAside52 = 0.0;
float gAside53 = 0.0;
float gAside54 = 0.0;
float gAside55 = 0.0;
float gAside56 = 0.0;
float gAside57 = 0.0;
float gAside58 = 0.0;
float gAside59 = 0.0;
float gAside60 = 0.0;
float gAside61 = 0.0;
float gAside62 = 0.0;
float gAside63 = 0.0;
float gAside64 = 0.0;
float gAside65 = 0.0;
float gAside66 = 0.0;
float gAside67 = 0.0;
float gAside68 = 0.0;
float gAside69 = 0.0;
float gAside70 = 0.0;
float gAside71 = 0.0;
float gAside72 = 0.0;
float gAside73 = 0.0;
float gAside74 = 0.0;
float gAside75 = 0.0;
float gAside76 = 0.0;
float gAside77 = 0.0;
float gAside78 = 0.0;
float gAside79 = 0.0;
float getAside(int i = 0)
{
   if (i == 0) return(gAside0);
   if (i == 1) return(gAside1);
   if (i == 2) return(gAside2);
   if (i == 3) return(gAside3);
   if (i == 4) return(gAside4);
   if (i == 5) return(gAside5);
   if (i == 6) return(gAside6);
   if (i == 7) return(gAside7);
   if (i == 8) return(gAside8);
   if (i == 9) return(gAside9);
   if (i == 10) return(gAside10);
   if (i == 11) return(gAside11);
   if (i == 12) return(gAside12);
   if (i == 13) return(gAside13);
   if (i == 14) return(gAside14);
   if (i == 15) return(gAside15);
   if (i == 16) return(gAside16);
   if (i == 17) return(gAside17);
   if (i == 18) return(gAside18);
   if (i == 19) return(gAside19);
   if (i == 20) return(gAside20);
   if (i == 21) return(gAside21);
   if (i == 22) return(gAside22);
   if (i == 23) return(gAside23);
   if (i == 24) return(gAside24);
   if (i == 25) return(gAside25);
   if (i == 26) return(gAside26);
   if (i == 27) return(gAside27);
   if (i == 28) return(gAside28);
   if (i == 29) return(gAside29);
   if (i == 30) return(gAside30);
   if (i == 31) return(gAside31);
   if (i == 32) return(gAside32);
   if (i == 33) return(gAside33);
   if (i == 34) return(gAside34);
   if (i == 35) return(gAside35);
   if (i == 36) return(gAside36);
   if (i == 37) return(gAside37);
   if (i == 38) return(gAside38);
   if (i == 39) return(gAside39);
   if (i == 40) return(gAside40);
   if (i == 41) return(gAside41);
   if (i == 42) return(gAside42);
   if (i == 43) return(gAside43);
   if (i == 44) return(gAside44);
   if (i == 45) return(gAside45);
   if (i == 46) return(gAside46);
   if (i == 47) return(gAside47);
   if (i == 48) return(gAside48);
   if (i == 49) return(gAside49);
   if (i == 50) return(gAside50);
   if (i == 51) return(gAside51);
   if (i == 52) return(gAside52);
   if (i == 53) return(gAside53);
   if (i == 54) return(gAside54);
   if (i == 55) return(gAside55);
   if (i == 56) return(gAside56);
   if (i == 57) return(gAside57);
   if (i == 58) return(gAside58);
   if (i == 59) return(gAside59);
   if (i == 60) return(gAside60);
   if (i == 61) return(gAside61);
   if (i == 62) return(gAside62);
   if (i == 63) return(gAside63);
   if (i == 64) return(gAside64);
   if (i == 65) return(gAside65);
   if (i == 66) return(gAside66);
   if (i == 67) return(gAside67);
   if (i == 68) return(gAside68);
   if (i == 69) return(gAside69);
   if (i == 70) return(gAside70);
   if (i == 71) return(gAside71);
   if (i == 72) return(gAside72);
   if (i == 73) return(gAside73);
   if (i == 74) return(gAside74);
   if (i == 75) return(gAside75);
   if (i == 76) return(gAside76);
   if (i == 77) return(gAside77);
   if (i == 78) return(gAside78);
   if (i == 79) return(gAside79);
   return(100000000.0);
}
void setAside(int i = 0, float v = 100000000.0)
{
   if (i == 0) gAside0 = v;
   if (i == 1) gAside1 = v;
   if (i == 2) gAside2 = v;
   if (i == 3) gAside3 = v;
   if (i == 4) gAside4 = v;
   if (i == 5) gAside5 = v;
   if (i == 6) gAside6 = v;
   if (i == 7) gAside7 = v;
   if (i == 8) gAside8 = v;
   if (i == 9) gAside9 = v;
   if (i == 10) gAside10 = v;
   if (i == 11) gAside11 = v;
   if (i == 12) gAside12 = v;
   if (i == 13) gAside13 = v;
   if (i == 14) gAside14 = v;
   if (i == 15) gAside15 = v;
   if (i == 16) gAside16 = v;
   if (i == 17) gAside17 = v;
   if (i == 18) gAside18 = v;
   if (i == 19) gAside19 = v;
   if (i == 20) gAside20 = v;
   if (i == 21) gAside21 = v;
   if (i == 22) gAside22 = v;
   if (i == 23) gAside23 = v;
   if (i == 24) gAside24 = v;
   if (i == 25) gAside25 = v;
   if (i == 26) gAside26 = v;
   if (i == 27) gAside27 = v;
   if (i == 28) gAside28 = v;
   if (i == 29) gAside29 = v;
   if (i == 30) gAside30 = v;
   if (i == 31) gAside31 = v;
   if (i == 32) gAside32 = v;
   if (i == 33) gAside33 = v;
   if (i == 34) gAside34 = v;
   if (i == 35) gAside35 = v;
   if (i == 36) gAside36 = v;
   if (i == 37) gAside37 = v;
   if (i == 38) gAside38 = v;
   if (i == 39) gAside39 = v;
   if (i == 40) gAside40 = v;
   if (i == 41) gAside41 = v;
   if (i == 42) gAside42 = v;
   if (i == 43) gAside43 = v;
   if (i == 44) gAside44 = v;
   if (i == 45) gAside45 = v;
   if (i == 46) gAside46 = v;
   if (i == 47) gAside47 = v;
   if (i == 48) gAside48 = v;
   if (i == 49) gAside49 = v;
   if (i == 50) gAside50 = v;
   if (i == 51) gAside51 = v;
   if (i == 52) gAside52 = v;
   if (i == 53) gAside53 = v;
   if (i == 54) gAside54 = v;
   if (i == 55) gAside55 = v;
   if (i == 56) gAside56 = v;
   if (i == 57) gAside57 = v;
   if (i == 58) gAside58 = v;
   if (i == 59) gAside59 = v;
   if (i == 60) gAside60 = v;
   if (i == 61) gAside61 = v;
   if (i == 62) gAside62 = v;
   if (i == 63) gAside63 = v;
   if (i == 64) gAside64 = v;
   if (i == 65) gAside65 = v;
   if (i == 66) gAside66 = v;
   if (i == 67) gAside67 = v;
   if (i == 68) gAside68 = v;
   if (i == 69) gAside69 = v;
   if (i == 70) gAside70 = v;
   if (i == 71) gAside71 = v;
   if (i == 72) gAside72 = v;
   if (i == 73) gAside73 = v;
   if (i == 74) gAside74 = v;
   if (i == 75) gAside75 = v;
   if (i == 76) gAside76 = v;
   if (i == 77) gAside77 = v;
   if (i == 78) gAside78 = v;
   if (i == 79) gAside79 = v;
}
int gPusher0 = -1;
int gPusher1 = -1;
int gPusher2 = -1;
int gPusher3 = -1;
int gPusher4 = -1;
int gPusher5 = -1;
int gPusher6 = -1;
int gPusher7 = -1;
int gPusher8 = -1;
int gPusher9 = -1;
int gPusher10 = -1;
int gPusher11 = -1;
int gPusher12 = -1;
int gPusher13 = -1;
int gPusher14 = -1;
int gPusher15 = -1;
int gPusher16 = -1;
int gPusher17 = -1;
int gPusher18 = -1;
int gPusher19 = -1;
int gPusher20 = -1;
int gPusher21 = -1;
int gPusher22 = -1;
int gPusher23 = -1;
int gPusher24 = -1;
int gPusher25 = -1;
int gPusher26 = -1;
int gPusher27 = -1;
int gPusher28 = -1;
int gPusher29 = -1;
int gPusher30 = -1;
int gPusher31 = -1;
int gPusher32 = -1;
int gPusher33 = -1;
int gPusher34 = -1;
int gPusher35 = -1;
int gPusher36 = -1;
int gPusher37 = -1;
int gPusher38 = -1;
int gPusher39 = -1;
int gPusher40 = -1;
int gPusher41 = -1;
int gPusher42 = -1;
int gPusher43 = -1;
int gPusher44 = -1;
int gPusher45 = -1;
int gPusher46 = -1;
int gPusher47 = -1;
int gPusher48 = -1;
int gPusher49 = -1;
int gPusher50 = -1;
int gPusher51 = -1;
int gPusher52 = -1;
int gPusher53 = -1;
int gPusher54 = -1;
int gPusher55 = -1;
int gPusher56 = -1;
int gPusher57 = -1;
int gPusher58 = -1;
int gPusher59 = -1;
int gPusher60 = -1;
int gPusher61 = -1;
int gPusher62 = -1;
int gPusher63 = -1;
int gPusher64 = -1;
int gPusher65 = -1;
int gPusher66 = -1;
int gPusher67 = -1;
int gPusher68 = -1;
int gPusher69 = -1;
int gPusher70 = -1;
int gPusher71 = -1;
int gPusher72 = -1;
int gPusher73 = -1;
int gPusher74 = -1;
int gPusher75 = -1;
int gPusher76 = -1;
int gPusher77 = -1;
int gPusher78 = -1;
int gPusher79 = -1;
int getPusher(int i = 0)
{
   if (i == 0) return(gPusher0);
   if (i == 1) return(gPusher1);
   if (i == 2) return(gPusher2);
   if (i == 3) return(gPusher3);
   if (i == 4) return(gPusher4);
   if (i == 5) return(gPusher5);
   if (i == 6) return(gPusher6);
   if (i == 7) return(gPusher7);
   if (i == 8) return(gPusher8);
   if (i == 9) return(gPusher9);
   if (i == 10) return(gPusher10);
   if (i == 11) return(gPusher11);
   if (i == 12) return(gPusher12);
   if (i == 13) return(gPusher13);
   if (i == 14) return(gPusher14);
   if (i == 15) return(gPusher15);
   if (i == 16) return(gPusher16);
   if (i == 17) return(gPusher17);
   if (i == 18) return(gPusher18);
   if (i == 19) return(gPusher19);
   if (i == 20) return(gPusher20);
   if (i == 21) return(gPusher21);
   if (i == 22) return(gPusher22);
   if (i == 23) return(gPusher23);
   if (i == 24) return(gPusher24);
   if (i == 25) return(gPusher25);
   if (i == 26) return(gPusher26);
   if (i == 27) return(gPusher27);
   if (i == 28) return(gPusher28);
   if (i == 29) return(gPusher29);
   if (i == 30) return(gPusher30);
   if (i == 31) return(gPusher31);
   if (i == 32) return(gPusher32);
   if (i == 33) return(gPusher33);
   if (i == 34) return(gPusher34);
   if (i == 35) return(gPusher35);
   if (i == 36) return(gPusher36);
   if (i == 37) return(gPusher37);
   if (i == 38) return(gPusher38);
   if (i == 39) return(gPusher39);
   if (i == 40) return(gPusher40);
   if (i == 41) return(gPusher41);
   if (i == 42) return(gPusher42);
   if (i == 43) return(gPusher43);
   if (i == 44) return(gPusher44);
   if (i == 45) return(gPusher45);
   if (i == 46) return(gPusher46);
   if (i == 47) return(gPusher47);
   if (i == 48) return(gPusher48);
   if (i == 49) return(gPusher49);
   if (i == 50) return(gPusher50);
   if (i == 51) return(gPusher51);
   if (i == 52) return(gPusher52);
   if (i == 53) return(gPusher53);
   if (i == 54) return(gPusher54);
   if (i == 55) return(gPusher55);
   if (i == 56) return(gPusher56);
   if (i == 57) return(gPusher57);
   if (i == 58) return(gPusher58);
   if (i == 59) return(gPusher59);
   if (i == 60) return(gPusher60);
   if (i == 61) return(gPusher61);
   if (i == 62) return(gPusher62);
   if (i == 63) return(gPusher63);
   if (i == 64) return(gPusher64);
   if (i == 65) return(gPusher65);
   if (i == 66) return(gPusher66);
   if (i == 67) return(gPusher67);
   if (i == 68) return(gPusher68);
   if (i == 69) return(gPusher69);
   if (i == 70) return(gPusher70);
   if (i == 71) return(gPusher71);
   if (i == 72) return(gPusher72);
   if (i == 73) return(gPusher73);
   if (i == 74) return(gPusher74);
   if (i == 75) return(gPusher75);
   if (i == 76) return(gPusher76);
   if (i == 77) return(gPusher77);
   if (i == 78) return(gPusher78);
   if (i == 79) return(gPusher79);
   return(-1);
}
void setPusher(int i = 0, int v = -1)
{
   if (i == 0) gPusher0 = v;
   if (i == 1) gPusher1 = v;
   if (i == 2) gPusher2 = v;
   if (i == 3) gPusher3 = v;
   if (i == 4) gPusher4 = v;
   if (i == 5) gPusher5 = v;
   if (i == 6) gPusher6 = v;
   if (i == 7) gPusher7 = v;
   if (i == 8) gPusher8 = v;
   if (i == 9) gPusher9 = v;
   if (i == 10) gPusher10 = v;
   if (i == 11) gPusher11 = v;
   if (i == 12) gPusher12 = v;
   if (i == 13) gPusher13 = v;
   if (i == 14) gPusher14 = v;
   if (i == 15) gPusher15 = v;
   if (i == 16) gPusher16 = v;
   if (i == 17) gPusher17 = v;
   if (i == 18) gPusher18 = v;
   if (i == 19) gPusher19 = v;
   if (i == 20) gPusher20 = v;
   if (i == 21) gPusher21 = v;
   if (i == 22) gPusher22 = v;
   if (i == 23) gPusher23 = v;
   if (i == 24) gPusher24 = v;
   if (i == 25) gPusher25 = v;
   if (i == 26) gPusher26 = v;
   if (i == 27) gPusher27 = v;
   if (i == 28) gPusher28 = v;
   if (i == 29) gPusher29 = v;
   if (i == 30) gPusher30 = v;
   if (i == 31) gPusher31 = v;
   if (i == 32) gPusher32 = v;
   if (i == 33) gPusher33 = v;
   if (i == 34) gPusher34 = v;
   if (i == 35) gPusher35 = v;
   if (i == 36) gPusher36 = v;
   if (i == 37) gPusher37 = v;
   if (i == 38) gPusher38 = v;
   if (i == 39) gPusher39 = v;
   if (i == 40) gPusher40 = v;
   if (i == 41) gPusher41 = v;
   if (i == 42) gPusher42 = v;
   if (i == 43) gPusher43 = v;
   if (i == 44) gPusher44 = v;
   if (i == 45) gPusher45 = v;
   if (i == 46) gPusher46 = v;
   if (i == 47) gPusher47 = v;
   if (i == 48) gPusher48 = v;
   if (i == 49) gPusher49 = v;
   if (i == 50) gPusher50 = v;
   if (i == 51) gPusher51 = v;
   if (i == 52) gPusher52 = v;
   if (i == 53) gPusher53 = v;
   if (i == 54) gPusher54 = v;
   if (i == 55) gPusher55 = v;
   if (i == 56) gPusher56 = v;
   if (i == 57) gPusher57 = v;
   if (i == 58) gPusher58 = v;
   if (i == 59) gPusher59 = v;
   if (i == 60) gPusher60 = v;
   if (i == 61) gPusher61 = v;
   if (i == 62) gPusher62 = v;
   if (i == 63) gPusher63 = v;
   if (i == 64) gPusher64 = v;
   if (i == 65) gPusher65 = v;
   if (i == 66) gPusher66 = v;
   if (i == 67) gPusher67 = v;
   if (i == 68) gPusher68 = v;
   if (i == 69) gPusher69 = v;
   if (i == 70) gPusher70 = v;
   if (i == 71) gPusher71 = v;
   if (i == 72) gPusher72 = v;
   if (i == 73) gPusher73 = v;
   if (i == 74) gPusher74 = v;
   if (i == 75) gPusher75 = v;
   if (i == 76) gPusher76 = v;
   if (i == 77) gPusher77 = v;
   if (i == 78) gPusher78 = v;
   if (i == 79) gPusher79 = v;
}
vector nose_0_2(int k = 0)
{
   if (k == 55) return(xsVectorSet(-8.06, 0, -58.31));
   if (k == 56) return(xsVectorSet(-5.21, 0, -59.40));
   if (k == 57) return(xsVectorSet(-2.38, 0, -60.41));
   if (k == 58) return(xsVectorSet(0.61, 0, -60.38));
   if (k == 59) return(xsVectorSet(3.04, 0, -58.53));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_0_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(4.13, 0, -55.63));
   if (k == 61) return(xsVectorSet(4.30, 0, -52.58));
   if (k == 62) return(xsVectorSet(4.20, 1, -49.57));
   if (k == 63) return(xsVectorSet(4.55, 0, -46.60));
   if (k == 64) return(xsVectorSet(5.69, 0, -43.81));
   if (k == 65) return(xsVectorSet(7.13, 0, -41.17));
   if (k == 66) return(xsVectorSet(8.41, 0, -38.46));
   if (k == 67) return(xsVectorSet(9.44, 0, -35.64));
   if (k == 68) return(xsVectorSet(10.36, 0, -32.78));
   if (k == 69) return(xsVectorSet(11.35, 0, -29.95));
   if (k == 70) return(xsVectorSet(12.62, 0, -27.23));
   if (k == 71) return(xsVectorSet(14.35, 0, -24.78));
   if (k == 72) return(xsVectorSet(16.70, 0, -22.89));
   if (k == 73) return(xsVectorSet(19.38, 0, -21.50));
   if (k == 74) return(xsVectorSet(22.11, 0, -20.25));
   if (k == 75) return(xsVectorSet(24.86, 1, -19.05));
   if (k == 76) return(xsVectorSet(27.70, 0, -18.08));
   if (k == 77) return(xsVectorSet(30.69, 0, -17.74));
   if (k == 78) return(xsVectorSet(33.65, 0, -18.30));
   if (k == 79) return(xsVectorSet(36.35, 0, -19.66));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_0_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(38.84, 0, -21.36));
   if (k == 81) return(xsVectorSet(41.31, 0, -23.06));
   if (k == 82) return(xsVectorSet(43.99, 0, -24.40));
   if (k == 83) return(xsVectorSet(46.95, 0, -24.96));
   if (k == 84) return(xsVectorSet(49.95, 0, -24.59));
   if (k == 85) return(xsVectorSet(52.79, 0, -23.55));
   if (k == 86) return(xsVectorSet(55.49, 0, -22.23));
   if (k == 87) return(xsVectorSet(58.26, 0, -21.09));
   if (k == 88) return(xsVectorSet(61.25, 0, -21.08));
   if (k == 89) return(xsVectorSet(63.95, 0, -22.53));
   if (k == 90) return(xsVectorSet(66.34, 0, -24.39));
   if (k == 91) return(xsVectorSet(68.73, 0, -26.19));
   if (k == 92) return(xsVectorSet(71.31, 0, -27.73));
   if (k == 93) return(xsVectorSet(74.09, 0, -28.86));
   if (k == 94) return(xsVectorSet(77.01, 0, -29.58));
   if (k == 95) return(xsVectorSet(80.00, 1, -29.93));
   if (k == 96) return(xsVectorSet(83.00, 1, -30.02));
   if (k == 97) return(xsVectorSet(86.00, 0, -29.98));
   if (k == 98) return(xsVectorSet(89.00, 0, -29.93));
   if (k == 99) return(xsVectorSet(92.00, 0, -29.92));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_0_5(int k = 0)
{
   if (k == 100) return(xsVectorSet(95.00, 0, -29.94));
   if (k == 101) return(xsVectorSet(98.00, 0, -29.93));
   if (k == 102) return(xsVectorSet(101.00, 0, -29.85));
   if (k == 103) return(xsVectorSet(104.00, 0, -29.93));
   if (k == 104) return(xsVectorSet(106.96, 0, -30.41));
   if (k == 105) return(xsVectorSet(109.93, 3, -30.88));
   if (k == 106) return(xsVectorSet(112.91, 3, -31.18));
   if (k == 107) return(xsVectorSet(115.91, 3, -31.32));
   if (k == 108) return(xsVectorSet(118.91, 3, -31.38));
   if (k == 109) return(xsVectorSet(121.91, 3, -31.39));
   if (k == 110) return(xsVectorSet(124.91, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_0_9(int k = 0)
{
   if (k == 181) return(xsVectorSet(116.54, 3, -28.75));
   if (k == 182) return(xsVectorSet(113.54, 3, -28.71));
   if (k == 183) return(xsVectorSet(110.55, 3, -28.51));
   if (k == 184) return(xsVectorSet(107.55, 0, -28.33));
   if (k == 185) return(xsVectorSet(104.55, 0, -28.22));
   if (k == 186) return(xsVectorSet(101.55, 0, -28.20));
   if (k == 187) return(xsVectorSet(98.55, 0, -28.27));
   if (k == 188) return(xsVectorSet(95.55, 0, -28.34));
   if (k == 189) return(xsVectorSet(92.56, 0, -28.11));
   if (k == 190) return(xsVectorSet(89.63, 0, -27.46));
   if (k == 191) return(xsVectorSet(86.71, 0, -26.76));
   if (k == 192) return(xsVectorSet(83.77, 0, -26.16));
   if (k == 193) return(xsVectorSet(80.82, 0, -25.63));
   if (k == 194) return(xsVectorSet(77.91, 0, -24.90));
   if (k == 195) return(xsVectorSet(75.16, 0, -23.70));
   if (k == 196) return(xsVectorSet(72.46, 0, -22.38));
   if (k == 197) return(xsVectorSet(69.71, 0, -21.18));
   if (k == 198) return(xsVectorSet(66.87, 0, -20.22));
   if (k == 199) return(xsVectorSet(63.94, 0, -19.56));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_0_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(60.96, 0, -19.24));
   if (k == 201) return(xsVectorSet(58.16, 0, -19.19));
   if (k == 202) return(xsVectorSet(56.06, 0, -19.22));
   if (k == 203) return(xsVectorSet(55.04, 0, -19.24));
   if (k == 204) return(xsVectorSet(54.78, 0, -19.24));
   if (k == 205) return(xsVectorSet(54.77, 0, -19.24));
   if (k == 206) return(xsVectorSet(54.77, 0, -19.24));
   if (k == 207) return(xsVectorSet(54.77, 0, -19.24));
   if (k == 208) return(xsVectorSet(54.77, 0, -19.24));
   if (k == 209) return(xsVectorSet(54.77, 0, -19.24));
   if (k == 210) return(xsVectorSet(54.77, 0, -19.24));
   if (k == 211) return(xsVectorSet(54.77, 0, -19.24));
   if (k == 212) return(xsVectorSet(54.77, 0, -19.24));
   if (k == 213) return(xsVectorSet(54.77, 0, -19.24));
   if (k == 214) return(xsVectorSet(54.56, 0, -19.24));
   if (k == 215) return(xsVectorSet(53.66, 0, -19.23));
   if (k == 216) return(xsVectorSet(51.68, 0, -19.16));
   if (k == 217) return(xsVectorSet(48.96, 0, -18.87));
   if (k == 218) return(xsVectorSet(46.02, 0, -18.28));
   if (k == 219) return(xsVectorSet(43.13, 0, -17.49));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_0_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(40.24, 0, -16.68));
   if (k == 221) return(xsVectorSet(37.31, 0, -16.01));
   if (k == 222) return(xsVectorSet(34.33, 0, -15.66));
   if (k == 223) return(xsVectorSet(31.33, 0, -15.73));
   if (k == 224) return(xsVectorSet(28.38, 0, -16.28));
   if (k == 225) return(xsVectorSet(25.54, 0, -17.29));
   if (k == 226) return(xsVectorSet(22.86, 0, -18.65));
   if (k == 227) return(xsVectorSet(20.29, 0, -20.20));
   if (k == 228) return(xsVectorSet(17.78, 0, -21.84));
   if (k == 229) return(xsVectorSet(15.34, 0, -23.59));
   if (k == 230) return(xsVectorSet(13.05, 0, -25.53));
   if (k == 231) return(xsVectorSet(11.00, 0, -27.72));
   if (k == 232) return(xsVectorSet(9.26, 0, -30.18));
   if (k == 233) return(xsVectorSet(7.84, 0, -32.82));
   if (k == 234) return(xsVectorSet(6.66, 0, -35.58));
   if (k == 235) return(xsVectorSet(5.59, 0, -38.39));
   if (k == 236) return(xsVectorSet(4.59, 1, -41.22));
   if (k == 237) return(xsVectorSet(3.74, 0, -44.09));
   if (k == 238) return(xsVectorSet(3.14, 0, -47.04));
   if (k == 239) return(xsVectorSet(2.85, 0, -50.03));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_0_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(2.74, 0, -53.02));
   if (k == 241) return(xsVectorSet(2.49, 0, -56.01));
   if (k == 242) return(xsVectorSet(1.62, 0, -58.88));
   if (k == 243) return(xsVectorSet(-0.78, 0, -60.70));
   if (k == 244) return(xsVectorSet(-3.91, 0, -60.46));
   if (k == 245) return(xsVectorSet(-6.75, 0, -59.31));
   if (k == 246) return(xsVectorSet(-9.57, 0, -58.31));
   if (k == 247) return(xsVectorSet(-12.57, 0, -58.48));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_0(int k = 0)
{
   if (k < 20) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 40) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 60) return(nose_0_2(k));
   if (k < 80) return(nose_0_3(k));
   if (k < 100) return(nose_0_4(k));
   if (k < 120) return(nose_0_5(k));
   if (k < 140) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 160) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 180) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 200) return(nose_0_9(k));
   if (k < 220) return(nose_0_10(k));
   if (k < 240) return(nose_0_11(k));
   if (k < 260) return(nose_0_12(k));
   if (k < 280) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 300) return(xsVectorSet(0.0, -1.0, 0.0));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(-8.47, 0, -4.61));
   if (k == 1) return(xsVectorSet(-9.11, 0, -4.62));
   if (k == 2) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 3) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 4) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 5) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 6) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 7) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 8) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 9) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 10) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 11) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 12) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 13) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 14) return(xsVectorSet(-9.21, 0, -4.62));
   if (k == 15) return(xsVectorSet(-9.25, 0, -4.62));
   if (k == 16) return(xsVectorSet(-9.68, 0, -4.64));
   if (k == 17) return(xsVectorSet(-11.02, 0, -4.76));
   if (k == 18) return(xsVectorSet(-13.22, 0, -5.59));
   if (k == 19) return(xsVectorSet(-13.85, 0, -8.44));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(-11.59, 0, -10.85));
   if (k == 21) return(xsVectorSet(-8.95, 0, -12.44));
   if (k == 22) return(xsVectorSet(-6.31, 0, -13.90));
   if (k == 23) return(xsVectorSet(-3.72, 0, -15.41));
   if (k == 24) return(xsVectorSet(-1.21, 0, -17.06));
   if (k == 25) return(xsVectorSet(1.22, 0, -18.81));
   if (k == 26) return(xsVectorSet(3.63, 0, -20.59));
   if (k == 27) return(xsVectorSet(6.10, 0, -22.31));
   if (k == 28) return(xsVectorSet(8.73, 0, -23.75));
   if (k == 29) return(xsVectorSet(11.59, 0, -24.66));
   if (k == 30) return(xsVectorSet(14.60, 0, -24.78));
   if (k == 31) return(xsVectorSet(17.54, 0, -24.07));
   if (k == 32) return(xsVectorSet(20.22, 0, -22.69));
   if (k == 33) return(xsVectorSet(22.67, 0, -20.93));
   if (k == 34) return(xsVectorSet(25.09, 1, -19.15));
   if (k == 35) return(xsVectorSet(27.78, 0, -17.84));
   if (k == 36) return(xsVectorSet(30.79, 0, -17.61));
   if (k == 37) return(xsVectorSet(33.73, 0, -18.34));
   if (k == 38) return(xsVectorSet(36.42, 0, -19.74));
   if (k == 39) return(xsVectorSet(38.90, 0, -21.43));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(41.39, 0, -23.11));
   if (k == 41) return(xsVectorSet(44.08, 0, -24.43));
   if (k == 42) return(xsVectorSet(47.04, 0, -24.97));
   if (k == 43) return(xsVectorSet(50.04, 0, -24.57));
   if (k == 44) return(xsVectorSet(52.87, 0, -23.51));
   if (k == 45) return(xsVectorSet(55.57, 0, -22.19));
   if (k == 46) return(xsVectorSet(58.35, 0, -21.07));
   if (k == 47) return(xsVectorSet(61.35, 0, -21.11));
   if (k == 48) return(xsVectorSet(64.03, 0, -22.59));
   if (k == 49) return(xsVectorSet(66.41, 0, -24.44));
   if (k == 50) return(xsVectorSet(68.81, 0, -26.25));
   if (k == 51) return(xsVectorSet(71.40, 0, -27.77));
   if (k == 52) return(xsVectorSet(74.18, 0, -28.89));
   if (k == 53) return(xsVectorSet(77.11, 0, -29.59));
   if (k == 54) return(xsVectorSet(80.09, 0, -29.94));
   if (k == 55) return(xsVectorSet(83.09, 1, -30.02));
   if (k == 56) return(xsVectorSet(86.09, 1, -29.98));
   if (k == 57) return(xsVectorSet(89.09, 0, -29.93));
   if (k == 58) return(xsVectorSet(92.09, 0, -29.92));
   if (k == 59) return(xsVectorSet(95.09, 0, -29.94));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(98.09, 0, -29.93));
   if (k == 61) return(xsVectorSet(101.09, 0, -29.85));
   if (k == 62) return(xsVectorSet(104.09, 0, -29.94));
   if (k == 63) return(xsVectorSet(107.05, 0, -30.42));
   if (k == 64) return(xsVectorSet(110.02, 3, -30.89));
   if (k == 65) return(xsVectorSet(113.00, 3, -31.19));
   if (k == 66) return(xsVectorSet(116.00, 3, -31.33));
   if (k == 67) return(xsVectorSet(119.00, 3, -31.38));
   if (k == 68) return(xsVectorSet(122.00, 3, -31.39));
   if (k == 69) return(xsVectorSet(125.00, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_5(int k = 0)
{
   if (k == 112) return(xsVectorSet(115.79, 3, -28.76));
   if (k == 113) return(xsVectorSet(112.79, 3, -28.67));
   if (k == 114) return(xsVectorSet(109.80, 3, -28.46));
   if (k == 115) return(xsVectorSet(106.80, 0, -28.29));
   if (k == 116) return(xsVectorSet(103.80, 0, -28.21));
   if (k == 117) return(xsVectorSet(100.80, 0, -28.21));
   if (k == 118) return(xsVectorSet(97.80, 0, -28.29));
   if (k == 119) return(xsVectorSet(94.80, 0, -28.33));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_6(int k = 0)
{
   if (k == 120) return(xsVectorSet(91.82, 0, -27.97));
   if (k == 121) return(xsVectorSet(88.90, 0, -27.28));
   if (k == 122) return(xsVectorSet(85.98, 0, -26.60));
   if (k == 123) return(xsVectorSet(83.03, 0, -26.03));
   if (k == 124) return(xsVectorSet(80.08, 0, -25.49));
   if (k == 125) return(xsVectorSet(77.21, 0, -24.63));
   if (k == 126) return(xsVectorSet(74.48, 0, -23.36));
   if (k == 127) return(xsVectorSet(71.78, 0, -22.06));
   if (k == 128) return(xsVectorSet(69.01, 0, -20.92));
   if (k == 129) return(xsVectorSet(66.14, 0, -20.02));
   if (k == 130) return(xsVectorSet(63.20, 0, -19.45));
   if (k == 131) return(xsVectorSet(60.20, 0, -19.21));
   if (k == 132) return(xsVectorSet(57.20, 0, -19.20));
   if (k == 133) return(xsVectorSet(54.20, 0, -19.24));
   if (k == 134) return(xsVectorSet(51.20, 0, -19.13));
   if (k == 135) return(xsVectorSet(48.22, 0, -18.75));
   if (k == 136) return(xsVectorSet(45.29, 0, -18.10));
   if (k == 137) return(xsVectorSet(42.41, 0, -17.29));
   if (k == 138) return(xsVectorSet(39.51, 0, -16.49));
   if (k == 139) return(xsVectorSet(36.57, 0, -15.89));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_7(int k = 0)
{
   if (k == 140) return(xsVectorSet(33.58, 0, -15.63));
   if (k == 141) return(xsVectorSet(30.58, 0, -15.82));
   if (k == 142) return(xsVectorSet(27.65, 0, -16.49));
   if (k == 143) return(xsVectorSet(24.86, 0, -17.61));
   if (k == 144) return(xsVectorSet(22.21, 0, -19.03));
   if (k == 145) return(xsVectorSet(19.66, 0, -20.60));
   if (k == 146) return(xsVectorSet(17.16, 0, -22.27));
   if (k == 147) return(xsVectorSet(14.75, 0, -24.06));
   if (k == 148) return(xsVectorSet(12.51, 0, -26.05));
   if (k == 149) return(xsVectorSet(10.53, 0, -28.31));
   if (k == 150) return(xsVectorSet(8.88, 0, -30.82));
   if (k == 151) return(xsVectorSet(7.53, 0, -33.51));
   if (k == 152) return(xsVectorSet(6.38, 0, -36.28));
   if (k == 153) return(xsVectorSet(5.33, 0, -39.09));
   if (k == 154) return(xsVectorSet(4.36, 1, -41.93));
   if (k == 155) return(xsVectorSet(3.56, 0, -44.82));
   if (k == 156) return(xsVectorSet(3.04, 0, -47.78));
   if (k == 157) return(xsVectorSet(2.82, 0, -50.78));
   if (k == 158) return(xsVectorSet(2.71, 0, -53.77));
   if (k == 159) return(xsVectorSet(2.36, 0, -56.75));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(1.20, 0, -59.51));
   if (k == 161) return(xsVectorSet(-1.57, 0, -60.81));
   if (k == 162) return(xsVectorSet(-4.64, 0, -60.21));
   if (k == 163) return(xsVectorSet(-7.44, 0, -59.00));
   if (k == 164) return(xsVectorSet(-10.32, 0, -58.20));
   if (k == 165) return(xsVectorSet(-13.28, 0, -58.78));
   if (k == 171) return(xsVectorSet(-8.82, 0, -58.17));
   if (k == 172) return(xsVectorSet(-5.90, 0, -59.09));
   if (k == 173) return(xsVectorSet(-3.11, 0, -60.22));
   if (k == 174) return(xsVectorSet(-0.14, 0, -60.54));
   if (k == 175) return(xsVectorSet(2.55, 0, -59.14));
   if (k == 176) return(xsVectorSet(3.97, 0, -56.39));
   if (k == 177) return(xsVectorSet(4.31, 0, -53.34));
   if (k == 178) return(xsVectorSet(4.21, 1, -50.32));
   if (k == 179) return(xsVectorSet(4.38, 0, -47.33));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(5.35, 0, -44.48));
   if (k == 181) return(xsVectorSet(6.77, 0, -41.83));
   if (k == 182) return(xsVectorSet(8.11, 0, -39.15));
   if (k == 183) return(xsVectorSet(9.20, 0, -36.35));
   if (k == 184) return(xsVectorSet(10.13, 0, -33.50));
   if (k == 185) return(xsVectorSet(11.09, 0, -30.65));
   if (k == 186) return(xsVectorSet(12.27, 0, -27.90));
   if (k == 187) return(xsVectorSet(13.86, 0, -25.35));
   if (k == 188) return(xsVectorSet(16.06, 0, -23.30));
   if (k == 189) return(xsVectorSet(18.70, 0, -21.83));
   if (k == 190) return(xsVectorSet(21.43, 0, -20.56));
   if (k == 191) return(xsVectorSet(24.16, 1, -19.35));
   if (k == 192) return(xsVectorSet(26.66, 0, -18.38));
   if (k == 193) return(xsVectorSet(28.46, 0, -17.92));
   if (k == 194) return(xsVectorSet(29.26, 0, -17.80));
   if (k == 195) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 196) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 197) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 198) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 199) return(xsVectorSet(29.42, 0, -17.79));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 201) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 202) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 203) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 204) return(xsVectorSet(29.42, 0, -17.79));
   if (k == 205) return(xsVectorSet(29.44, 0, -17.78));
   if (k == 206) return(xsVectorSet(29.76, 0, -17.76));
   if (k == 207) return(xsVectorSet(30.90, 0, -17.75));
   if (k == 208) return(xsVectorSet(33.08, 0, -18.11));
   if (k == 209) return(xsVectorSet(35.70, 0, -19.27));
   if (k == 210) return(xsVectorSet(38.23, 0, -20.93));
   if (k == 211) return(xsVectorSet(40.68, 0, -22.65));
   if (k == 212) return(xsVectorSet(43.30, 0, -24.12));
   if (k == 213) return(xsVectorSet(46.19, 0, -24.91));
   if (k == 214) return(xsVectorSet(49.21, 0, -24.76));
   if (k == 215) return(xsVectorSet(52.09, 0, -23.86));
   if (k == 216) return(xsVectorSet(54.82, 0, -22.57));
   if (k == 217) return(xsVectorSet(57.55, 0, -21.33));
   if (k == 218) return(xsVectorSet(60.51, 0, -20.91));
   if (k == 219) return(xsVectorSet(63.32, 0, -22.10));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(65.75, 0, -23.92));
   if (k == 221) return(xsVectorSet(68.12, 0, -25.76));
   if (k == 222) return(xsVectorSet(70.65, 0, -27.38));
   if (k == 223) return(xsVectorSet(73.38, 0, -28.62));
   if (k == 224) return(xsVectorSet(76.28, 0, -29.43));
   if (k == 225) return(xsVectorSet(79.25, 1, -29.87));
   if (k == 226) return(xsVectorSet(82.25, 0, -30.02));
   if (k == 227) return(xsVectorSet(85.25, 0, -30.00));
   if (k == 228) return(xsVectorSet(88.25, 0, -29.94));
   if (k == 229) return(xsVectorSet(91.25, 0, -29.92));
   if (k == 230) return(xsVectorSet(94.25, 0, -29.93));
   if (k == 231) return(xsVectorSet(97.25, 0, -29.94));
   if (k == 232) return(xsVectorSet(100.25, 0, -29.87));
   if (k == 233) return(xsVectorSet(103.25, 1, -29.87));
   if (k == 234) return(xsVectorSet(106.22, 0, -30.27));
   if (k == 235) return(xsVectorSet(109.18, 3, -30.78));
   if (k == 236) return(xsVectorSet(112.16, 3, -31.12));
   if (k == 237) return(xsVectorSet(115.16, 3, -31.30));
   if (k == 238) return(xsVectorSet(118.16, 3, -31.37));
   if (k == 239) return(xsVectorSet(121.16, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(124.16, 3, -31.39));
   if (k == 241) return(xsVectorSet(127.16, 3, -31.38));
   if (k == 254) return(xsVectorSet(116.54, 3, -28.75));
   if (k == 255) return(xsVectorSet(113.54, 3, -28.71));
   if (k == 256) return(xsVectorSet(110.55, 3, -28.51));
   if (k == 257) return(xsVectorSet(107.55, 0, -28.33));
   if (k == 258) return(xsVectorSet(104.55, 0, -28.22));
   if (k == 259) return(xsVectorSet(101.55, 0, -28.20));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_13(int k = 0)
{
   if (k == 260) return(xsVectorSet(98.55, 0, -28.27));
   if (k == 261) return(xsVectorSet(95.55, 0, -28.34));
   if (k == 262) return(xsVectorSet(92.56, 0, -28.11));
   if (k == 263) return(xsVectorSet(89.63, 0, -27.46));
   if (k == 264) return(xsVectorSet(86.71, 0, -26.76));
   if (k == 265) return(xsVectorSet(83.77, 0, -26.16));
   if (k == 266) return(xsVectorSet(80.82, 0, -25.63));
   if (k == 267) return(xsVectorSet(77.91, 0, -24.90));
   if (k == 268) return(xsVectorSet(75.16, 0, -23.70));
   if (k == 269) return(xsVectorSet(72.46, 0, -22.38));
   if (k == 270) return(xsVectorSet(69.71, 0, -21.18));
   if (k == 271) return(xsVectorSet(66.87, 0, -20.22));
   if (k == 272) return(xsVectorSet(63.94, 0, -19.56));
   if (k == 273) return(xsVectorSet(60.95, 0, -19.24));
   if (k == 274) return(xsVectorSet(57.95, 0, -19.19));
   if (k == 275) return(xsVectorSet(54.95, 0, -19.23));
   if (k == 276) return(xsVectorSet(51.95, 0, -19.17));
   if (k == 277) return(xsVectorSet(48.97, 0, -18.87));
   if (k == 278) return(xsVectorSet(46.02, 0, -18.29));
   if (k == 279) return(xsVectorSet(43.11, 0, -17.56));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(40.20, 0, -16.83));
   if (k == 281) return(xsVectorSet(37.25, 0, -16.25));
   if (k == 282) return(xsVectorSet(34.29, 0, -15.77));
   if (k == 283) return(xsVectorSet(31.36, 0, -15.13));
   if (k == 284) return(xsVectorSet(28.69, 0, -13.76));
   if (k == 285) return(xsVectorSet(26.71, 0, -11.46));
   if (k == 286) return(xsVectorSet(25.43, 0, -8.72));
   if (k == 287) return(xsVectorSet(24.33, 0, -5.92));
   if (k == 288) return(xsVectorSet(22.83, 0, -3.33));
   if (k == 289) return(xsVectorSet(20.51, 0, -1.41));
   if (k == 290) return(xsVectorSet(17.68, 0, -0.31));
   if (k == 291) return(xsVectorSet(14.94, 0, 0.89));
   if (k == 292) return(xsVectorSet(12.22, 0, 2.12));
   if (k == 293) return(xsVectorSet(9.20, 0, 2.14));
   if (k == 294) return(xsVectorSet(6.27, 0, 1.39));
   if (k == 295) return(xsVectorSet(3.52, 0, 0.16));
   if (k == 296) return(xsVectorSet(0.99, 0, -1.48));
   if (k == 297) return(xsVectorSet(-1.50, 0, -3.16));
   if (k == 298) return(xsVectorSet(-4.25, 0, -4.25));
   if (k == 299) return(xsVectorSet(-6.81, 0, -4.57));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_1(int k = 0)
{
   if (k < 20) return(nose_1_0(k));
   if (k < 40) return(nose_1_1(k));
   if (k < 60) return(nose_1_2(k));
   if (k < 80) return(nose_1_3(k));
   if (k < 100) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 120) return(nose_1_5(k));
   if (k < 140) return(nose_1_6(k));
   if (k < 160) return(nose_1_7(k));
   if (k < 180) return(nose_1_8(k));
   if (k < 200) return(nose_1_9(k));
   if (k < 220) return(nose_1_10(k));
   if (k < 240) return(nose_1_11(k));
   if (k < 260) return(nose_1_12(k));
   if (k < 280) return(nose_1_13(k));
   if (k < 300) return(nose_1_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(-4.90, 0, -14.70));
   if (k == 1) return(xsVectorSet(-4.59, 0, -14.89));
   if (k == 2) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 3) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 4) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 5) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 6) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 7) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 8) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 9) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 10) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 11) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 12) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 13) return(xsVectorSet(-4.57, 0, -14.90));
   if (k == 14) return(xsVectorSet(-4.46, 0, -14.97));
   if (k == 15) return(xsVectorSet(-3.83, 0, -15.35));
   if (k == 16) return(xsVectorSet(-2.33, 0, -16.31));
   if (k == 17) return(xsVectorSet(-0.16, 0, -17.80));
   if (k == 18) return(xsVectorSet(2.24, 0, -19.57));
   if (k == 19) return(xsVectorSet(4.66, 0, -21.34));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(7.18, 0, -22.97));
   if (k == 21) return(xsVectorSet(9.91, 0, -24.22));
   if (k == 22) return(xsVectorSet(12.86, 0, -24.82));
   if (k == 23) return(xsVectorSet(15.87, 0, -24.58));
   if (k == 24) return(xsVectorSet(18.71, 0, -23.55));
   if (k == 25) return(xsVectorSet(21.28, 0, -21.97));
   if (k == 26) return(xsVectorSet(23.68, 1, -20.16));
   if (k == 27) return(xsVectorSet(26.17, 0, -18.50));
   if (k == 28) return(xsVectorSet(29.04, 0, -17.61));
   if (k == 29) return(xsVectorSet(32.06, 0, -17.82));
   if (k == 30) return(xsVectorSet(34.90, 0, -18.87));
   if (k == 31) return(xsVectorSet(37.48, 0, -20.44));
   if (k == 32) return(xsVectorSet(39.94, 0, -22.16));
   if (k == 33) return(xsVectorSet(42.49, 0, -23.74));
   if (k == 34) return(xsVectorSet(45.31, 0, -24.77));
   if (k == 35) return(xsVectorSet(48.32, 0, -24.90));
   if (k == 36) return(xsVectorSet(51.26, 0, -24.18));
   if (k == 37) return(xsVectorSet(54.02, 0, -22.96));
   if (k == 38) return(xsVectorSet(56.72, 0, -21.65));
   if (k == 39) return(xsVectorSet(59.61, 0, -20.86));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(62.54, 0, -21.64));
   if (k == 41) return(xsVectorSet(65.05, 0, -23.36));
   if (k == 42) return(xsVectorSet(67.41, 0, -25.23));
   if (k == 43) return(xsVectorSet(69.88, 0, -26.93));
   if (k == 44) return(xsVectorSet(72.55, 0, -28.29));
   if (k == 45) return(xsVectorSet(75.41, 0, -29.23));
   if (k == 46) return(xsVectorSet(78.36, 0, -29.78));
   if (k == 47) return(xsVectorSet(81.36, 0, -30.00));
   if (k == 48) return(xsVectorSet(84.36, 0, -30.01));
   if (k == 49) return(xsVectorSet(87.36, 1, -29.95));
   if (k == 50) return(xsVectorSet(90.36, 1, -29.92));
   if (k == 51) return(xsVectorSet(93.36, 0, -29.93));
   if (k == 52) return(xsVectorSet(96.36, 0, -29.94));
   if (k == 53) return(xsVectorSet(99.36, 1, -29.90));
   if (k == 54) return(xsVectorSet(102.36, 1, -29.84));
   if (k == 55) return(xsVectorSet(105.35, 0, -30.12));
   if (k == 56) return(xsVectorSet(108.31, 3, -30.64));
   if (k == 57) return(xsVectorSet(111.28, 3, -31.04));
   if (k == 58) return(xsVectorSet(114.27, 3, -31.26));
   if (k == 59) return(xsVectorSet(117.27, 3, -31.36));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(120.27, 3, -31.39));
   if (k == 61) return(xsVectorSet(123.27, 3, -31.39));
   if (k == 62) return(xsVectorSet(126.27, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2_5(int k = 0)
{
   if (k == 115) return(xsVectorSet(115.79, 3, -28.76));
   if (k == 116) return(xsVectorSet(112.79, 3, -28.67));
   if (k == 117) return(xsVectorSet(109.80, 3, -28.46));
   if (k == 118) return(xsVectorSet(106.80, 0, -28.29));
   if (k == 119) return(xsVectorSet(103.80, 0, -28.21));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2_6(int k = 0)
{
   if (k == 120) return(xsVectorSet(100.80, 0, -28.21));
   if (k == 121) return(xsVectorSet(97.80, 0, -28.29));
   if (k == 122) return(xsVectorSet(94.80, 0, -28.33));
   if (k == 123) return(xsVectorSet(91.82, 0, -27.97));
   if (k == 124) return(xsVectorSet(88.90, 0, -27.28));
   if (k == 125) return(xsVectorSet(85.98, 0, -26.60));
   if (k == 126) return(xsVectorSet(83.03, 0, -26.03));
   if (k == 127) return(xsVectorSet(80.08, 0, -25.49));
   if (k == 128) return(xsVectorSet(77.21, 0, -24.63));
   if (k == 129) return(xsVectorSet(74.48, 0, -23.36));
   if (k == 130) return(xsVectorSet(71.78, 0, -22.06));
   if (k == 131) return(xsVectorSet(69.01, 0, -20.92));
   if (k == 132) return(xsVectorSet(66.14, 0, -20.02));
   if (k == 133) return(xsVectorSet(63.20, 0, -19.45));
   if (k == 134) return(xsVectorSet(60.20, 0, -19.21));
   if (k == 135) return(xsVectorSet(57.20, 0, -19.20));
   if (k == 136) return(xsVectorSet(54.20, 0, -19.24));
   if (k == 137) return(xsVectorSet(51.20, 0, -19.13));
   if (k == 138) return(xsVectorSet(48.22, 0, -18.75));
   if (k == 139) return(xsVectorSet(45.29, 0, -18.10));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2_7(int k = 0)
{
   if (k == 140) return(xsVectorSet(42.41, 0, -17.29));
   if (k == 141) return(xsVectorSet(39.51, 0, -16.49));
   if (k == 142) return(xsVectorSet(36.57, 0, -15.89));
   if (k == 143) return(xsVectorSet(33.58, 0, -15.63));
   if (k == 144) return(xsVectorSet(30.58, 0, -15.82));
   if (k == 145) return(xsVectorSet(27.65, 0, -16.49));
   if (k == 146) return(xsVectorSet(24.86, 0, -17.61));
   if (k == 147) return(xsVectorSet(22.21, 0, -19.03));
   if (k == 148) return(xsVectorSet(19.66, 0, -20.60));
   if (k == 149) return(xsVectorSet(17.16, 0, -22.27));
   if (k == 150) return(xsVectorSet(14.75, 0, -24.06));
   if (k == 151) return(xsVectorSet(12.51, 0, -26.05));
   if (k == 152) return(xsVectorSet(10.53, 0, -28.31));
   if (k == 153) return(xsVectorSet(8.88, 0, -30.82));
   if (k == 154) return(xsVectorSet(7.53, 0, -33.51));
   if (k == 155) return(xsVectorSet(6.38, 0, -36.28));
   if (k == 156) return(xsVectorSet(5.33, 0, -39.09));
   if (k == 157) return(xsVectorSet(4.36, 1, -41.93));
   if (k == 158) return(xsVectorSet(3.56, 0, -44.82));
   if (k == 159) return(xsVectorSet(3.04, 0, -47.78));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(2.82, 0, -50.78));
   if (k == 161) return(xsVectorSet(2.71, 0, -53.77));
   if (k == 162) return(xsVectorSet(2.36, 0, -56.75));
   if (k == 163) return(xsVectorSet(1.20, 0, -59.51));
   if (k == 164) return(xsVectorSet(-1.57, 0, -60.81));
   if (k == 165) return(xsVectorSet(-4.64, 0, -60.21));
   if (k == 166) return(xsVectorSet(-7.44, 0, -59.00));
   if (k == 167) return(xsVectorSet(-10.32, 0, -58.20));
   if (k == 168) return(xsVectorSet(-13.28, 0, -58.78));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2_12(int k = 0)
{
   if (k == 256) return(xsVectorSet(-9.58, 0, -58.13));
   if (k == 257) return(xsVectorSet(-6.60, 0, -58.79));
   if (k == 258) return(xsVectorSet(-3.82, 0, -59.97));
   if (k == 259) return(xsVectorSet(-0.89, 0, -60.59));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2_13(int k = 0)
{
   if (k == 260) return(xsVectorSet(1.97, 0, -59.67));
   if (k == 261) return(xsVectorSet(3.74, 0, -57.13));
   if (k == 262) return(xsVectorSet(4.29, 0, -54.10));
   if (k == 263) return(xsVectorSet(4.24, 1, -51.07));
   if (k == 264) return(xsVectorSet(4.27, 0, -48.07));
   if (k == 265) return(xsVectorSet(5.04, 0, -45.17));
   if (k == 266) return(xsVectorSet(6.41, 0, -42.49));
   if (k == 267) return(xsVectorSet(7.80, 0, -39.83));
   if (k == 268) return(xsVectorSet(8.95, 0, -37.06));
   if (k == 269) return(xsVectorSet(9.90, 0, -34.21));
   if (k == 270) return(xsVectorSet(10.80, 0, -31.35));
   if (k == 271) return(xsVectorSet(11.87, 0, -28.55));
   if (k == 272) return(xsVectorSet(13.32, 0, -25.92));
   if (k == 273) return(xsVectorSet(15.43, 0, -23.77));
   if (k == 274) return(xsVectorSet(18.16, 0, -22.45));
   if (k == 275) return(xsVectorSet(20.83, 0, -21.09));
   if (k == 276) return(xsVectorSet(22.97, 0, -18.98));
   if (k == 277) return(xsVectorSet(24.33, 0, -16.29));
   if (k == 278) return(xsVectorSet(25.10, 0, -13.36));
   if (k == 279) return(xsVectorSet(25.38, 0, -10.37));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(25.09, 0, -7.37));
   if (k == 281) return(xsVectorSet(24.02, 0, -4.55));
   if (k == 282) return(xsVectorSet(22.03, 0, -2.28));
   if (k == 283) return(xsVectorSet(19.33, 0, -0.87));
   if (k == 284) return(xsVectorSet(16.47, 0, 0.08));
   if (k == 285) return(xsVectorSet(13.85, 0, 1.53));
   if (k == 286) return(xsVectorSet(10.95, 0, 2.26));
   if (k == 287) return(xsVectorSet(7.94, 0, 1.89));
   if (k == 288) return(xsVectorSet(5.08, 0, 0.93));
   if (k == 289) return(xsVectorSet(2.42, 0, -0.50));
   if (k == 290) return(xsVectorSet(-0.04, 0, -2.22));
   if (k == 291) return(xsVectorSet(-2.63, 0, -3.72));
   if (k == 292) return(xsVectorSet(-5.54, 0, -4.47));
   if (k == 293) return(xsVectorSet(-8.56, 0, -4.61));
   if (k == 294) return(xsVectorSet(-11.54, 0, -4.86));
   if (k == 295) return(xsVectorSet(-13.96, 0, -6.55));
   if (k == 296) return(xsVectorSet(-13.03, 0, -9.63));
   if (k == 297) return(xsVectorSet(-10.48, 1, -11.56));
   if (k == 298) return(xsVectorSet(-7.95, 0, -12.99));
   if (k == 299) return(xsVectorSet(-5.96, 0, -14.09));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_2(int k = 0)
{
   if (k < 20) return(nose_2_0(k));
   if (k < 40) return(nose_2_1(k));
   if (k < 60) return(nose_2_2(k));
   if (k < 80) return(nose_2_3(k));
   if (k < 100) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 120) return(nose_2_5(k));
   if (k < 140) return(nose_2_6(k));
   if (k < 160) return(nose_2_7(k));
   if (k < 180) return(nose_2_8(k));
   if (k < 200) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 220) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 240) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 260) return(nose_2_12(k));
   if (k < 280) return(nose_2_13(k));
   if (k < 300) return(nose_2_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 1) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 2) return(xsVectorSet(31.26, 0, -15.74));
   if (k == 3) return(xsVectorSet(30.51, 0, -15.83));
   if (k == 4) return(xsVectorSet(28.74, 0, -16.18));
   if (k == 5) return(xsVectorSet(26.22, 0, -17.01));
   if (k == 6) return(xsVectorSet(23.52, 0, -18.29));
   if (k == 7) return(xsVectorSet(20.93, 0, -19.80));
   if (k == 8) return(xsVectorSet(18.40, 0, -21.43));
   if (k == 9) return(xsVectorSet(15.94, 0, -23.14));
   if (k == 10) return(xsVectorSet(13.60, 0, -25.02));
   if (k == 11) return(xsVectorSet(11.48, 0, -27.15));
   if (k == 12) return(xsVectorSet(9.66, 0, -29.54));
   if (k == 13) return(xsVectorSet(8.17, 0, -32.15));
   if (k == 14) return(xsVectorSet(6.94, 0, -34.89));
   if (k == 15) return(xsVectorSet(5.85, 0, -37.68));
   if (k == 16) return(xsVectorSet(4.83, 1, -40.51));
   if (k == 17) return(xsVectorSet(3.93, 1, -43.37));
   if (k == 18) return(xsVectorSet(3.26, 0, -46.29));
   if (k == 19) return(xsVectorSet(2.90, 0, -49.28));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(2.77, 0, -52.28));
   if (k == 21) return(xsVectorSet(2.59, 0, -55.27));
   if (k == 22) return(xsVectorSet(1.94, 0, -58.20));
   if (k == 23) return(xsVectorSet(-0.02, 0, -60.45));
   if (k == 24) return(xsVectorSet(-3.15, 0, -60.66));
   if (k == 25) return(xsVectorSet(-6.06, 0, -59.62));
   if (k == 26) return(xsVectorSet(-8.85, 0, -58.49));
   if (k == 27) return(xsVectorSet(-11.83, 0, -58.28));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_2(int k = 0)
{
   if (k == 57) return(xsVectorSet(-9.58, 0, -58.13));
   if (k == 58) return(xsVectorSet(-6.60, 0, -58.79));
   if (k == 59) return(xsVectorSet(-3.82, 0, -59.97));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(-0.89, 0, -60.60));
   if (k == 61) return(xsVectorSet(1.97, 0, -59.67));
   if (k == 62) return(xsVectorSet(3.74, 0, -57.13));
   if (k == 63) return(xsVectorSet(4.29, 0, -54.10));
   if (k == 64) return(xsVectorSet(4.24, 1, -51.07));
   if (k == 65) return(xsVectorSet(4.27, 0, -48.07));
   if (k == 66) return(xsVectorSet(5.04, 0, -45.17));
   if (k == 67) return(xsVectorSet(6.41, 0, -42.49));
   if (k == 68) return(xsVectorSet(7.80, 0, -39.83));
   if (k == 69) return(xsVectorSet(8.95, 0, -37.06));
   if (k == 70) return(xsVectorSet(9.90, 0, -34.21));
   if (k == 71) return(xsVectorSet(10.83, 0, -31.36));
   if (k == 72) return(xsVectorSet(11.94, 0, -28.57));
   if (k == 73) return(xsVectorSet(13.42, 0, -25.96));
   if (k == 74) return(xsVectorSet(15.45, 0, -23.75));
   if (k == 75) return(xsVectorSet(18.03, 0, -22.17));
   if (k == 76) return(xsVectorSet(20.74, 0, -20.87));
   if (k == 77) return(xsVectorSet(23.48, 0, -19.64));
   if (k == 78) return(xsVectorSet(26.26, 0, -18.52));
   if (k == 79) return(xsVectorSet(29.18, 0, -17.81));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(32.19, 0, -17.90));
   if (k == 81) return(xsVectorSet(35.04, 0, -18.91));
   if (k == 82) return(xsVectorSet(37.61, 0, -20.49));
   if (k == 83) return(xsVectorSet(40.06, 0, -22.23));
   if (k == 84) return(xsVectorSet(42.62, 0, -23.80));
   if (k == 85) return(xsVectorSet(45.45, 0, -24.80));
   if (k == 86) return(xsVectorSet(48.46, 0, -24.88));
   if (k == 87) return(xsVectorSet(51.39, 0, -24.13));
   if (k == 88) return(xsVectorSet(54.14, 0, -22.90));
   if (k == 89) return(xsVectorSet(56.85, 0, -21.60));
   if (k == 90) return(xsVectorSet(59.75, 0, -20.86));
   if (k == 91) return(xsVectorSet(62.66, 0, -21.70));
   if (k == 92) return(xsVectorSet(65.16, 0, -23.45));
   if (k == 93) return(xsVectorSet(67.52, 0, -25.31));
   if (k == 94) return(xsVectorSet(70.00, 0, -27.01));
   if (k == 95) return(xsVectorSet(72.68, 0, -28.35));
   if (k == 96) return(xsVectorSet(75.54, 0, -29.27));
   if (k == 97) return(xsVectorSet(78.50, 0, -29.79));
   if (k == 98) return(xsVectorSet(81.50, 0, -30.00));
   if (k == 99) return(xsVectorSet(84.50, 0, -30.01));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_5(int k = 0)
{
   if (k == 100) return(xsVectorSet(87.50, 0, -29.95));
   if (k == 101) return(xsVectorSet(90.50, 1, -29.92));
   if (k == 102) return(xsVectorSet(93.50, 0, -29.93));
   if (k == 103) return(xsVectorSet(96.50, 0, -29.94));
   if (k == 104) return(xsVectorSet(99.50, 0, -29.89));
   if (k == 105) return(xsVectorSet(102.50, 1, -29.84));
   if (k == 106) return(xsVectorSet(105.49, 0, -30.14));
   if (k == 107) return(xsVectorSet(108.44, 3, -30.66));
   if (k == 108) return(xsVectorSet(111.42, 3, -31.05));
   if (k == 109) return(xsVectorSet(114.41, 3, -31.27));
   if (k == 110) return(xsVectorSet(117.41, 3, -31.36));
   if (k == 111) return(xsVectorSet(120.41, 3, -31.39));
   if (k == 112) return(xsVectorSet(123.41, 3, -31.39));
   if (k == 113) return(xsVectorSet(126.41, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_7(int k = 0)
{
   if (k == 142) return(xsVectorSet(116.54, 3, -28.75));
   if (k == 143) return(xsVectorSet(113.54, 3, -28.71));
   if (k == 144) return(xsVectorSet(110.55, 3, -28.51));
   if (k == 145) return(xsVectorSet(107.55, 0, -28.33));
   if (k == 146) return(xsVectorSet(104.55, 0, -28.22));
   if (k == 147) return(xsVectorSet(101.55, 0, -28.20));
   if (k == 148) return(xsVectorSet(98.55, 0, -28.27));
   if (k == 149) return(xsVectorSet(95.55, 0, -28.34));
   if (k == 150) return(xsVectorSet(92.56, 0, -28.11));
   if (k == 151) return(xsVectorSet(89.63, 0, -27.46));
   if (k == 152) return(xsVectorSet(86.71, 0, -26.76));
   if (k == 153) return(xsVectorSet(83.77, 0, -26.16));
   if (k == 154) return(xsVectorSet(80.82, 0, -25.63));
   if (k == 155) return(xsVectorSet(77.91, 0, -24.90));
   if (k == 156) return(xsVectorSet(75.16, 0, -23.70));
   if (k == 157) return(xsVectorSet(72.46, 0, -22.38));
   if (k == 158) return(xsVectorSet(69.71, 0, -21.18));
   if (k == 159) return(xsVectorSet(67.02, 0, -20.26));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(64.87, 0, -19.73));
   if (k == 161) return(xsVectorSet(63.74, 0, -19.53));
   if (k == 162) return(xsVectorSet(63.42, 0, -19.48));
   if (k == 163) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 164) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 165) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 166) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 167) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 168) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 169) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 170) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 171) return(xsVectorSet(63.40, 0, -19.47));
   if (k == 172) return(xsVectorSet(63.24, 0, -19.45));
   if (k == 173) return(xsVectorSet(62.46, 0, -19.36));
   if (k == 174) return(xsVectorSet(60.61, 0, -19.23));
   if (k == 175) return(xsVectorSet(57.93, 0, -19.19));
   if (k == 176) return(xsVectorSet(54.95, 0, -19.23));
   if (k == 177) return(xsVectorSet(51.95, 0, -19.17));
   if (k == 178) return(xsVectorSet(48.97, 0, -18.87));
   if (k == 179) return(xsVectorSet(46.02, 0, -18.29));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(43.11, 0, -17.56));
   if (k == 181) return(xsVectorSet(40.20, 0, -16.83));
   if (k == 182) return(xsVectorSet(37.25, 0, -16.25));
   if (k == 183) return(xsVectorSet(34.29, 0, -15.77));
   if (k == 184) return(xsVectorSet(31.36, 0, -15.13));
   if (k == 185) return(xsVectorSet(28.69, 0, -13.76));
   if (k == 186) return(xsVectorSet(26.71, 0, -11.46));
   if (k == 187) return(xsVectorSet(25.43, 0, -8.72));
   if (k == 188) return(xsVectorSet(24.33, 0, -5.92));
   if (k == 189) return(xsVectorSet(22.83, 0, -3.33));
   if (k == 190) return(xsVectorSet(20.51, 0, -1.41));
   if (k == 191) return(xsVectorSet(17.68, 0, -0.31));
   if (k == 192) return(xsVectorSet(14.94, 0, 0.89));
   if (k == 193) return(xsVectorSet(12.22, 0, 2.12));
   if (k == 194) return(xsVectorSet(9.20, 0, 2.14));
   if (k == 195) return(xsVectorSet(6.27, 0, 1.39));
   if (k == 196) return(xsVectorSet(3.52, 0, 0.16));
   if (k == 197) return(xsVectorSet(0.99, 0, -1.48));
   if (k == 198) return(xsVectorSet(-1.50, 0, -3.16));
   if (k == 199) return(xsVectorSet(-4.28, 0, -4.26));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(-7.28, 0, -4.59));
   if (k == 201) return(xsVectorSet(-10.29, 0, -4.68));
   if (k == 202) return(xsVectorSet(-13.14, 0, -5.53));
   if (k == 203) return(xsVectorSet(-13.85, 0, -8.44));
   if (k == 204) return(xsVectorSet(-11.59, 0, -10.85));
   if (k == 205) return(xsVectorSet(-8.95, 0, -12.44));
   if (k == 206) return(xsVectorSet(-6.31, 0, -13.90));
   if (k == 207) return(xsVectorSet(-3.72, 0, -15.41));
   if (k == 208) return(xsVectorSet(-1.21, 0, -17.06));
   if (k == 209) return(xsVectorSet(1.22, 0, -18.81));
   if (k == 210) return(xsVectorSet(3.63, 0, -20.59));
   if (k == 211) return(xsVectorSet(6.10, 0, -22.31));
   if (k == 212) return(xsVectorSet(8.73, 0, -23.75));
   if (k == 213) return(xsVectorSet(11.59, 0, -24.66));
   if (k == 214) return(xsVectorSet(14.60, 0, -24.78));
   if (k == 215) return(xsVectorSet(17.54, 0, -24.07));
   if (k == 216) return(xsVectorSet(20.22, 0, -22.69));
   if (k == 217) return(xsVectorSet(22.67, 0, -20.93));
   if (k == 218) return(xsVectorSet(25.09, 1, -19.15));
   if (k == 219) return(xsVectorSet(27.78, 0, -17.84));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(30.79, 0, -17.61));
   if (k == 221) return(xsVectorSet(33.73, 0, -18.34));
   if (k == 222) return(xsVectorSet(36.42, 0, -19.74));
   if (k == 223) return(xsVectorSet(38.90, 0, -21.43));
   if (k == 224) return(xsVectorSet(41.39, 0, -23.11));
   if (k == 225) return(xsVectorSet(44.08, 0, -24.43));
   if (k == 226) return(xsVectorSet(47.04, 0, -24.97));
   if (k == 227) return(xsVectorSet(50.04, 0, -24.57));
   if (k == 228) return(xsVectorSet(52.87, 0, -23.51));
   if (k == 229) return(xsVectorSet(55.57, 0, -22.19));
   if (k == 230) return(xsVectorSet(58.35, 0, -21.07));
   if (k == 231) return(xsVectorSet(61.35, 0, -21.11));
   if (k == 232) return(xsVectorSet(64.03, 0, -22.59));
   if (k == 233) return(xsVectorSet(66.41, 0, -24.44));
   if (k == 234) return(xsVectorSet(68.81, 0, -26.25));
   if (k == 235) return(xsVectorSet(71.40, 0, -27.77));
   if (k == 236) return(xsVectorSet(74.18, 0, -28.89));
   if (k == 237) return(xsVectorSet(77.11, 0, -29.59));
   if (k == 238) return(xsVectorSet(80.09, 0, -29.94));
   if (k == 239) return(xsVectorSet(83.09, 1, -30.02));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(86.09, 1, -29.98));
   if (k == 241) return(xsVectorSet(89.09, 0, -29.93));
   if (k == 242) return(xsVectorSet(92.09, 0, -29.92));
   if (k == 243) return(xsVectorSet(95.09, 0, -29.94));
   if (k == 244) return(xsVectorSet(98.09, 0, -29.93));
   if (k == 245) return(xsVectorSet(101.09, 0, -29.85));
   if (k == 246) return(xsVectorSet(104.09, 0, -29.94));
   if (k == 247) return(xsVectorSet(107.05, 0, -30.42));
   if (k == 248) return(xsVectorSet(110.02, 3, -30.89));
   if (k == 249) return(xsVectorSet(113.00, 3, -31.19));
   if (k == 250) return(xsVectorSet(116.00, 3, -31.33));
   if (k == 251) return(xsVectorSet(119.00, 3, -31.38));
   if (k == 252) return(xsVectorSet(122.00, 3, -31.39));
   if (k == 253) return(xsVectorSet(125.00, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_13(int k = 0)
{
   if (k == 262) return(xsVectorSet(117.29, 3, -28.73));
   if (k == 263) return(xsVectorSet(114.29, 3, -28.75));
   if (k == 264) return(xsVectorSet(111.29, 3, -28.56));
   if (k == 265) return(xsVectorSet(108.30, 3, -28.37));
   if (k == 266) return(xsVectorSet(105.30, 0, -28.24));
   if (k == 267) return(xsVectorSet(102.30, 0, -28.20));
   if (k == 268) return(xsVectorSet(99.30, 0, -28.24));
   if (k == 269) return(xsVectorSet(96.30, 0, -28.33));
   if (k == 270) return(xsVectorSet(93.31, 0, -28.22));
   if (k == 271) return(xsVectorSet(90.36, 0, -27.64));
   if (k == 272) return(xsVectorSet(87.44, 0, -26.93));
   if (k == 273) return(xsVectorSet(84.51, 0, -26.30));
   if (k == 274) return(xsVectorSet(81.56, 0, -25.77));
   if (k == 275) return(xsVectorSet(78.63, 0, -25.13));
   if (k == 276) return(xsVectorSet(75.83, 0, -24.02));
   if (k == 277) return(xsVectorSet(73.14, 0, -22.70));
   if (k == 278) return(xsVectorSet(70.41, 0, -21.46));
   if (k == 279) return(xsVectorSet(67.59, 0, -20.43));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(64.68, 0, -19.69));
   if (k == 281) return(xsVectorSet(61.70, 0, -19.29));
   if (k == 282) return(xsVectorSet(58.70, 0, -19.19));
   if (k == 283) return(xsVectorSet(55.70, 0, -19.23));
   if (k == 284) return(xsVectorSet(52.70, 0, -19.21));
   if (k == 285) return(xsVectorSet(49.71, 0, -18.98));
   if (k == 286) return(xsVectorSet(46.75, 0, -18.46));
   if (k == 287) return(xsVectorSet(43.85, 0, -17.70));
   if (k == 288) return(xsVectorSet(40.96, 0, -16.87));
   if (k == 289) return(xsVectorSet(38.05, 0, -16.15));
   if (k == 290) return(xsVectorSet(35.22, 0, -15.72));
   if (k == 291) return(xsVectorSet(32.97, 0, -15.63));
   if (k == 292) return(xsVectorSet(31.77, 0, -15.69));
   if (k == 293) return(xsVectorSet(31.42, 0, -15.72));
   if (k == 294) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 295) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 296) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 297) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 298) return(xsVectorSet(31.40, 0, -15.72));
   if (k == 299) return(xsVectorSet(31.40, 0, -15.72));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_3(int k = 0)
{
   if (k < 20) return(nose_3_0(k));
   if (k < 40) return(nose_3_1(k));
   if (k < 60) return(nose_3_2(k));
   if (k < 80) return(nose_3_3(k));
   if (k < 100) return(nose_3_4(k));
   if (k < 120) return(nose_3_5(k));
   if (k < 140) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 160) return(nose_3_7(k));
   if (k < 180) return(nose_3_8(k));
   if (k < 200) return(nose_3_9(k));
   if (k < 220) return(nose_3_10(k));
   if (k < 240) return(nose_3_11(k));
   if (k < 260) return(nose_3_12(k));
   if (k < 280) return(nose_3_13(k));
   if (k < 300) return(nose_3_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(-6.76, 0, -59.40));
   if (k == 1) return(xsVectorSet(-9.58, 0, -58.35));
   if (k == 2) return(xsVectorSet(-12.57, 0, -58.46));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_1(int k = 0)
{
   if (k == 38) return(xsVectorSet(-8.07, 0, -58.24));
   if (k == 39) return(xsVectorSet(-5.20, 0, -59.32));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(-2.38, 0, -60.38));
   if (k == 41) return(xsVectorSet(0.61, 0, -60.40));
   if (k == 42) return(xsVectorSet(3.07, 0, -58.61));
   if (k == 43) return(xsVectorSet(4.22, 0, -55.70));
   if (k == 44) return(xsVectorSet(4.39, 1, -52.61));
   if (k == 45) return(xsVectorSet(4.25, 1, -49.58));
   if (k == 46) return(xsVectorSet(4.56, 0, -46.60));
   if (k == 47) return(xsVectorSet(5.66, 0, -43.80));
   if (k == 48) return(xsVectorSet(7.10, 0, -41.16));
   if (k == 49) return(xsVectorSet(8.40, 0, -38.45));
   if (k == 50) return(xsVectorSet(9.45, 0, -35.64));
   if (k == 51) return(xsVectorSet(10.37, 0, -32.78));
   if (k == 52) return(xsVectorSet(11.35, 0, -29.95));
   if (k == 53) return(xsVectorSet(12.61, 0, -27.23));
   if (k == 54) return(xsVectorSet(14.33, 0, -24.76));
   if (k == 55) return(xsVectorSet(16.67, 0, -22.86));
   if (k == 56) return(xsVectorSet(19.36, 0, -21.47));
   if (k == 57) return(xsVectorSet(22.10, 0, -20.23));
   if (k == 58) return(xsVectorSet(24.86, 1, -19.04));
   if (k == 59) return(xsVectorSet(27.69, 0, -18.06));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(30.68, 0, -17.71));
   if (k == 61) return(xsVectorSet(33.65, 0, -18.25));
   if (k == 62) return(xsVectorSet(36.37, 0, -19.61));
   if (k == 63) return(xsVectorSet(38.86, 0, -21.33));
   if (k == 64) return(xsVectorSet(41.32, 0, -23.04));
   if (k == 65) return(xsVectorSet(43.94, 0, -24.39));
   if (k == 66) return(xsVectorSet(46.37, 0, -24.96));
   if (k == 67) return(xsVectorSet(47.92, 0, -24.98));
   if (k == 68) return(xsVectorSet(48.48, 0, -24.93));
   if (k == 69) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 70) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 71) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 72) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 73) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 74) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 75) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 76) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 77) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 78) return(xsVectorSet(48.55, 0, -24.92));
   if (k == 79) return(xsVectorSet(48.61, 0, -24.91));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(49.12, 0, -24.83));
   if (k == 81) return(xsVectorSet(50.56, 0, -24.47));
   if (k == 82) return(xsVectorSet(52.86, 0, -23.57));
   if (k == 83) return(xsVectorSet(55.50, 0, -22.27));
   if (k == 84) return(xsVectorSet(58.27, 0, -21.10));
   if (k == 85) return(xsVectorSet(61.25, 0, -21.04));
   if (k == 86) return(xsVectorSet(63.97, 0, -22.46));
   if (k == 87) return(xsVectorSet(66.37, 0, -24.34));
   if (k == 88) return(xsVectorSet(68.75, 0, -26.17));
   if (k == 89) return(xsVectorSet(71.31, 0, -27.73));
   if (k == 90) return(xsVectorSet(74.09, 0, -28.87));
   if (k == 91) return(xsVectorSet(77.01, 0, -29.60));
   if (k == 92) return(xsVectorSet(79.99, 1, -29.96));
   if (k == 93) return(xsVectorSet(83.00, 1, -30.04));
   if (k == 94) return(xsVectorSet(86.00, 0, -30.00));
   if (k == 95) return(xsVectorSet(89.00, 0, -29.94));
   if (k == 96) return(xsVectorSet(92.00, 0, -29.93));
   if (k == 97) return(xsVectorSet(95.00, 0, -29.94));
   if (k == 98) return(xsVectorSet(98.00, 0, -29.93));
   if (k == 99) return(xsVectorSet(101.00, 0, -29.86));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_5(int k = 0)
{
   if (k == 100) return(xsVectorSet(104.00, 0, -29.92));
   if (k == 101) return(xsVectorSet(106.97, 0, -30.39));
   if (k == 102) return(xsVectorSet(109.93, 3, -30.87));
   if (k == 103) return(xsVectorSet(112.91, 3, -31.18));
   if (k == 104) return(xsVectorSet(115.91, 3, -31.33));
   if (k == 105) return(xsVectorSet(118.91, 3, -31.38));
   if (k == 106) return(xsVectorSet(121.91, 3, -31.39));
   if (k == 107) return(xsVectorSet(124.91, 3, -31.39));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_12(int k = 0)
{
   if (k == 249) return(xsVectorSet(116.54, 3, -28.75));
   if (k == 250) return(xsVectorSet(113.54, 3, -28.72));
   if (k == 251) return(xsVectorSet(110.55, 3, -28.52));
   if (k == 252) return(xsVectorSet(107.55, 0, -28.33));
   if (k == 253) return(xsVectorSet(104.55, 0, -28.22));
   if (k == 254) return(xsVectorSet(101.55, 0, -28.20));
   if (k == 255) return(xsVectorSet(98.55, 0, -28.26));
   if (k == 256) return(xsVectorSet(95.55, 0, -28.34));
   if (k == 257) return(xsVectorSet(92.56, 0, -28.12));
   if (k == 258) return(xsVectorSet(89.63, 0, -27.48));
   if (k == 259) return(xsVectorSet(86.71, 0, -26.77));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_13(int k = 0)
{
   if (k == 260) return(xsVectorSet(83.77, 0, -26.16));
   if (k == 261) return(xsVectorSet(80.82, 0, -25.63));
   if (k == 262) return(xsVectorSet(77.91, 0, -24.91));
   if (k == 263) return(xsVectorSet(75.15, 0, -23.72));
   if (k == 264) return(xsVectorSet(72.46, 0, -22.39));
   if (k == 265) return(xsVectorSet(69.71, 0, -21.19));
   if (k == 266) return(xsVectorSet(66.87, 0, -20.21));
   if (k == 267) return(xsVectorSet(63.94, 0, -19.54));
   if (k == 268) return(xsVectorSet(60.96, 0, -19.22));
   if (k == 269) return(xsVectorSet(57.95, 0, -19.18));
   if (k == 270) return(xsVectorSet(54.95, 0, -19.22));
   if (k == 271) return(xsVectorSet(51.95, 0, -19.18));
   if (k == 272) return(xsVectorSet(48.96, 0, -18.88));
   if (k == 273) return(xsVectorSet(46.02, 0, -18.30));
   if (k == 274) return(xsVectorSet(43.12, 0, -17.51));
   if (k == 275) return(xsVectorSet(40.24, 0, -16.68));
   if (k == 276) return(xsVectorSet(37.31, 0, -16.01));
   if (k == 277) return(xsVectorSet(34.34, 0, -15.65));
   if (k == 278) return(xsVectorSet(31.33, 0, -15.71));
   if (k == 279) return(xsVectorSet(28.37, 0, -16.25));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(25.54, 0, -17.26));
   if (k == 281) return(xsVectorSet(22.85, 0, -18.62));
   if (k == 282) return(xsVectorSet(20.28, 0, -20.18));
   if (k == 283) return(xsVectorSet(17.77, 0, -21.83));
   if (k == 284) return(xsVectorSet(15.33, 0, -23.58));
   if (k == 285) return(xsVectorSet(13.04, 0, -25.52));
   if (k == 286) return(xsVectorSet(10.98, 0, -27.71));
   if (k == 287) return(xsVectorSet(9.24, 0, -30.16));
   if (k == 288) return(xsVectorSet(7.82, 0, -32.81));
   if (k == 289) return(xsVectorSet(6.64, 0, -35.57));
   if (k == 290) return(xsVectorSet(5.57, 0, -38.38));
   if (k == 291) return(xsVectorSet(4.58, 1, -41.22));
   if (k == 292) return(xsVectorSet(3.73, 0, -44.09));
   if (k == 293) return(xsVectorSet(3.13, 0, -47.03));
   if (k == 294) return(xsVectorSet(2.84, 0, -50.02));
   if (k == 295) return(xsVectorSet(2.73, 0, -53.02));
   if (k == 296) return(xsVectorSet(2.49, 0, -56.01));
   if (k == 297) return(xsVectorSet(1.64, 0, -58.89));
   if (k == 298) return(xsVectorSet(-0.71, 0, -60.76));
   if (k == 299) return(xsVectorSet(-3.87, 0, -60.58));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_4(int k = 0)
{
   if (k < 20) return(nose_4_0(k));
   if (k < 40) return(nose_4_1(k));
   if (k < 60) return(nose_4_2(k));
   if (k < 80) return(nose_4_3(k));
   if (k < 100) return(nose_4_4(k));
   if (k < 120) return(nose_4_5(k));
   if (k < 140) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 160) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 180) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 200) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 220) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 240) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 260) return(nose_4_12(k));
   if (k < 280) return(nose_4_13(k));
   if (k < 300) return(nose_4_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(58.72, 0, -20.31));
   if (k == 1) return(xsVectorSet(55.75, 0, -20.47));
   if (k == 2) return(xsVectorSet(52.81, 0, -21.04));
   if (k == 3) return(xsVectorSet(49.79, 0, -21.49));
   if (k == 4) return(xsVectorSet(46.78, 0, -21.49));
   if (k == 5) return(xsVectorSet(43.89, 0, -20.89));
   if (k == 6) return(xsVectorSet(41.12, 0, -19.79));
   if (k == 7) return(xsVectorSet(38.31, 0, -18.61));
   if (k == 8) return(xsVectorSet(35.49, 0, -17.52));
   if (k == 9) return(xsVectorSet(32.65, 0, -16.57));
   if (k == 10) return(xsVectorSet(29.80, 0, -15.62));
   if (k == 11) return(xsVectorSet(27.22, 0, -14.07));
   if (k == 12) return(xsVectorSet(25.24, 0, -11.93));
   if (k == 13) return(xsVectorSet(23.75, 0, -9.36));
   if (k == 14) return(xsVectorSet(22.75, 0, -6.53));
   if (k == 15) return(xsVectorSet(21.44, 0, -3.71));
   if (k == 16) return(xsVectorSet(19.36, 0, -1.57));
   if (k == 17) return(xsVectorSet(16.94, 0, 0.11));
   if (k == 18) return(xsVectorSet(14.16, 0, 1.20));
   if (k == 19) return(xsVectorSet(11.20, 0, 1.57));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(8.24, 0, 1.20));
   if (k == 21) return(xsVectorSet(5.47, 0, 0.12));
   if (k == 22) return(xsVectorSet(2.79, 0, -1.31));
   if (k == 23) return(xsVectorSet(-0.03, 0, -2.53));
   if (k == 24) return(xsVectorSet(-2.89, 0, -3.44));
   if (k == 25) return(xsVectorSet(-5.62, 0, -2.63));
   if (k == 26) return(xsVectorSet(-8.29, 0, -1.31));
   if (k == 27) return(xsVectorSet(-11.32, 0, -0.21));
   if (k == 28) return(xsVectorSet(-13.73, 0, 0.76));
   if (k == 29) return(xsVectorSet(-15.31, 0, 1.42));
   if (k == 30) return(xsVectorSet(-15.94, 0, 1.65));
   if (k == 31) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 32) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 33) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 34) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 35) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 36) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 37) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 38) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 39) return(xsVectorSet(-16.05, 0, 1.69));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(-16.08, 0, 1.70));
   if (k == 41) return(xsVectorSet(-16.47, 0, 1.81));
   if (k == 42) return(xsVectorSet(-17.78, 0, 1.91));
   if (k == 43) return(xsVectorSet(-19.66, 0, 0.63));
   if (k == 44) return(xsVectorSet(-20.19, 0, -1.49));
   if (k == 45) return(xsVectorSet(-18.96, 0, -4.04));
   if (k == 46) return(xsVectorSet(-16.03, 0, -5.55));
   if (k == 47) return(xsVectorSet(-12.65, 0, -7.11));
   if (k == 48) return(xsVectorSet(-9.95, 0, -8.48));
   if (k == 49) return(xsVectorSet(-7.23, 0, -9.74));
   if (k == 50) return(xsVectorSet(-4.47, 0, -10.93));
   if (k == 51) return(xsVectorSet(-2.06, 0, -12.71));
   if (k == 52) return(xsVectorSet(-0.32, 0, -15.05));
   if (k == 53) return(xsVectorSet(1.33, 0, -17.60));
   if (k == 54) return(xsVectorSet(3.46, 0, -19.84));
   if (k == 55) return(xsVectorSet(6.01, 0, -21.27));
   if (k == 56) return(xsVectorSet(8.83, 0, -22.21));
   if (k == 57) return(xsVectorSet(11.81, 0, -22.43));
   if (k == 58) return(xsVectorSet(14.74, 0, -21.90));
   if (k == 59) return(xsVectorSet(17.46, 0, -20.67));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(19.85, 0, -18.87));
   if (k == 61) return(xsVectorSet(22.34, 0, -17.06));
   if (k == 62) return(xsVectorSet(25.22, 0, -16.11));
   if (k == 63) return(xsVectorSet(28.13, 0, -15.86));
   if (k == 64) return(xsVectorSet(31.09, 0, -16.25));
   if (k == 65) return(xsVectorSet(33.98, 0, -17.12));
   if (k == 66) return(xsVectorSet(36.85, 0, -18.16));
   if (k == 67) return(xsVectorSet(39.64, 0, -19.31));
   if (k == 68) return(xsVectorSet(42.42, 0, -20.45));
   if (k == 69) return(xsVectorSet(45.30, 0, -21.31));
   if (k == 70) return(xsVectorSet(48.25, 0, -21.48));
   if (k == 71) return(xsVectorSet(51.20, 0, -21.13));
   if (k == 72) return(xsVectorSet(54.18, 0, -20.58));
   if (k == 73) return(xsVectorSet(57.21, 0, -20.22));
   if (k == 74) return(xsVectorSet(60.19, 0, -20.43));
   if (k == 75) return(xsVectorSet(63.04, 0, -21.19));
   if (k == 76) return(xsVectorSet(65.87, 0, -22.25));
   if (k == 77) return(xsVectorSet(68.64, 0, -23.46));
   if (k == 78) return(xsVectorSet(71.40, 0, -24.67));
   if (k == 79) return(xsVectorSet(74.20, 0, -25.76));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(77.06, 0, -26.63));
   if (k == 81) return(xsVectorSet(79.99, 0, -27.25));
   if (k == 82) return(xsVectorSet(82.96, 0, -27.68));
   if (k == 83) return(xsVectorSet(85.95, 0, -27.97));
   if (k == 84) return(xsVectorSet(88.94, 0, -28.26));
   if (k == 85) return(xsVectorSet(91.92, 0, -28.62));
   if (k == 86) return(xsVectorSet(94.92, 0, -28.80));
   if (k == 87) return(xsVectorSet(97.91, 0, -28.87));
   if (k == 88) return(xsVectorSet(100.91, 0, -29.04));
   if (k == 89) return(xsVectorSet(103.91, 0, -29.13));
   if (k == 90) return(xsVectorSet(106.91, 0, -29.21));
   if (k == 91) return(xsVectorSet(109.91, 3, -29.30));
   if (k == 92) return(xsVectorSet(112.91, 3, -29.38));
   if (k == 93) return(xsVectorSet(115.91, 3, -29.43));
   if (k == 94) return(xsVectorSet(118.91, 3, -29.44));
   if (k == 95) return(xsVectorSet(121.91, 3, -29.46));
   if (k == 96) return(xsVectorSet(124.91, 3, -29.47));
   if (k == 97) return(xsVectorSet(127.91, 3, -29.47));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_5(int k = 0)
{
   if (k == 117) return(xsVectorSet(117.38, 3, -29.44));
   if (k == 118) return(xsVectorSet(114.38, 3, -29.41));
   if (k == 119) return(xsVectorSet(111.38, 3, -29.34));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_6(int k = 0)
{
   if (k == 120) return(xsVectorSet(108.38, 3, -29.25));
   if (k == 121) return(xsVectorSet(105.38, 0, -29.17));
   if (k == 122) return(xsVectorSet(102.39, 0, -29.09));
   if (k == 123) return(xsVectorSet(99.39, 0, -28.98));
   if (k == 124) return(xsVectorSet(96.39, 0, -28.84));
   if (k == 125) return(xsVectorSet(93.39, 0, -28.72));
   if (k == 126) return(xsVectorSet(90.40, 0, -28.47));
   if (k == 127) return(xsVectorSet(87.43, 0, -28.10));
   if (k == 128) return(xsVectorSet(84.43, 0, -27.87));
   if (k == 129) return(xsVectorSet(81.45, 0, -27.53));
   if (k == 130) return(xsVectorSet(78.51, 0, -26.98));
   if (k == 131) return(xsVectorSet(75.87, 0, -26.28));
   if (k == 132) return(xsVectorSet(73.98, 0, -25.65));
   if (k == 133) return(xsVectorSet(73.13, 0, -25.32));
   if (k == 134) return(xsVectorSet(72.94, 0, -25.24));
   if (k == 135) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 136) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 137) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 138) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 139) return(xsVectorSet(72.93, 0, -25.24));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_7(int k = 0)
{
   if (k == 140) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 141) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 142) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 143) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 144) return(xsVectorSet(72.69, 0, -25.14));
   if (k == 145) return(xsVectorSet(71.76, 0, -24.75));
   if (k == 146) return(xsVectorSet(69.85, 0, -23.90));
   if (k == 147) return(xsVectorSet(67.30, 0, -22.75));
   if (k == 148) return(xsVectorSet(64.53, 0, -21.61));
   if (k == 149) return(xsVectorSet(61.67, 0, -20.72));
   if (k == 150) return(xsVectorSet(58.72, 0, -20.31));
   if (k == 151) return(xsVectorSet(55.75, 0, -20.47));
   if (k == 152) return(xsVectorSet(52.81, 0, -21.04));
   if (k == 153) return(xsVectorSet(49.79, 0, -21.49));
   if (k == 154) return(xsVectorSet(46.78, 0, -21.49));
   if (k == 155) return(xsVectorSet(43.89, 0, -20.89));
   if (k == 156) return(xsVectorSet(41.12, 0, -19.79));
   if (k == 157) return(xsVectorSet(38.31, 0, -18.61));
   if (k == 158) return(xsVectorSet(35.49, 0, -17.52));
   if (k == 159) return(xsVectorSet(32.65, 0, -16.57));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(29.80, 0, -15.62));
   if (k == 161) return(xsVectorSet(27.22, 0, -14.07));
   if (k == 162) return(xsVectorSet(25.24, 0, -11.93));
   if (k == 163) return(xsVectorSet(23.75, 0, -9.36));
   if (k == 164) return(xsVectorSet(22.75, 0, -6.53));
   if (k == 165) return(xsVectorSet(21.44, 0, -3.71));
   if (k == 166) return(xsVectorSet(19.36, 0, -1.57));
   if (k == 167) return(xsVectorSet(16.94, 0, 0.11));
   if (k == 168) return(xsVectorSet(14.16, 0, 1.20));
   if (k == 169) return(xsVectorSet(11.20, 0, 1.57));
   if (k == 170) return(xsVectorSet(8.24, 0, 1.20));
   if (k == 171) return(xsVectorSet(5.47, 0, 0.12));
   if (k == 172) return(xsVectorSet(2.79, 0, -1.31));
   if (k == 173) return(xsVectorSet(-0.03, 0, -2.53));
   if (k == 174) return(xsVectorSet(-2.89, 0, -3.44));
   if (k == 175) return(xsVectorSet(-5.62, 0, -2.63));
   if (k == 176) return(xsVectorSet(-8.29, 0, -1.31));
   if (k == 177) return(xsVectorSet(-11.32, 0, -0.21));
   if (k == 178) return(xsVectorSet(-13.73, 0, 0.76));
   if (k == 179) return(xsVectorSet(-15.31, 0, 1.42));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(-15.94, 0, 1.65));
   if (k == 181) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 182) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 183) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 184) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 185) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 186) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 187) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 188) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 189) return(xsVectorSet(-16.05, 0, 1.69));
   if (k == 190) return(xsVectorSet(-16.08, 0, 1.70));
   if (k == 191) return(xsVectorSet(-16.47, 0, 1.81));
   if (k == 192) return(xsVectorSet(-17.78, 0, 1.91));
   if (k == 193) return(xsVectorSet(-19.66, 0, 0.63));
   if (k == 194) return(xsVectorSet(-20.19, 0, -1.49));
   if (k == 195) return(xsVectorSet(-18.96, 0, -4.04));
   if (k == 196) return(xsVectorSet(-16.03, 0, -5.55));
   if (k == 197) return(xsVectorSet(-12.65, 0, -7.11));
   if (k == 198) return(xsVectorSet(-9.95, 0, -8.48));
   if (k == 199) return(xsVectorSet(-7.23, 0, -9.74));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(-4.47, 0, -10.93));
   if (k == 201) return(xsVectorSet(-2.06, 0, -12.71));
   if (k == 202) return(xsVectorSet(-0.32, 0, -15.05));
   if (k == 203) return(xsVectorSet(1.33, 0, -17.60));
   if (k == 204) return(xsVectorSet(3.46, 0, -19.84));
   if (k == 205) return(xsVectorSet(6.01, 0, -21.27));
   if (k == 206) return(xsVectorSet(8.83, 0, -22.21));
   if (k == 207) return(xsVectorSet(11.81, 0, -22.43));
   if (k == 208) return(xsVectorSet(14.74, 0, -21.90));
   if (k == 209) return(xsVectorSet(17.46, 0, -20.67));
   if (k == 210) return(xsVectorSet(19.85, 0, -18.87));
   if (k == 211) return(xsVectorSet(22.34, 0, -17.06));
   if (k == 212) return(xsVectorSet(25.22, 0, -16.11));
   if (k == 213) return(xsVectorSet(28.13, 0, -15.86));
   if (k == 214) return(xsVectorSet(31.09, 0, -16.25));
   if (k == 215) return(xsVectorSet(33.98, 0, -17.12));
   if (k == 216) return(xsVectorSet(36.85, 0, -18.16));
   if (k == 217) return(xsVectorSet(39.64, 0, -19.31));
   if (k == 218) return(xsVectorSet(42.42, 0, -20.45));
   if (k == 219) return(xsVectorSet(45.30, 0, -21.31));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(48.25, 0, -21.48));
   if (k == 221) return(xsVectorSet(51.20, 0, -21.13));
   if (k == 222) return(xsVectorSet(54.18, 0, -20.58));
   if (k == 223) return(xsVectorSet(57.21, 0, -20.22));
   if (k == 224) return(xsVectorSet(60.19, 0, -20.43));
   if (k == 225) return(xsVectorSet(63.04, 0, -21.19));
   if (k == 226) return(xsVectorSet(65.87, 0, -22.25));
   if (k == 227) return(xsVectorSet(68.64, 0, -23.46));
   if (k == 228) return(xsVectorSet(71.40, 0, -24.67));
   if (k == 229) return(xsVectorSet(74.20, 0, -25.76));
   if (k == 230) return(xsVectorSet(77.06, 0, -26.63));
   if (k == 231) return(xsVectorSet(79.99, 0, -27.25));
   if (k == 232) return(xsVectorSet(82.96, 0, -27.68));
   if (k == 233) return(xsVectorSet(85.95, 0, -27.97));
   if (k == 234) return(xsVectorSet(88.94, 0, -28.26));
   if (k == 235) return(xsVectorSet(91.92, 0, -28.62));
   if (k == 236) return(xsVectorSet(94.92, 0, -28.80));
   if (k == 237) return(xsVectorSet(97.91, 0, -28.87));
   if (k == 238) return(xsVectorSet(100.91, 0, -29.04));
   if (k == 239) return(xsVectorSet(103.91, 0, -29.13));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(106.91, 0, -29.21));
   if (k == 241) return(xsVectorSet(109.91, 3, -29.30));
   if (k == 242) return(xsVectorSet(112.91, 3, -29.38));
   if (k == 243) return(xsVectorSet(115.91, 3, -29.43));
   if (k == 244) return(xsVectorSet(118.91, 3, -29.44));
   if (k == 245) return(xsVectorSet(121.91, 3, -29.46));
   if (k == 246) return(xsVectorSet(124.91, 3, -29.47));
   if (k == 247) return(xsVectorSet(127.91, 3, -29.47));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_13(int k = 0)
{
   if (k == 267) return(xsVectorSet(117.38, 3, -29.44));
   if (k == 268) return(xsVectorSet(114.38, 3, -29.41));
   if (k == 269) return(xsVectorSet(111.38, 3, -29.34));
   if (k == 270) return(xsVectorSet(108.38, 3, -29.25));
   if (k == 271) return(xsVectorSet(105.38, 0, -29.17));
   if (k == 272) return(xsVectorSet(102.39, 0, -29.09));
   if (k == 273) return(xsVectorSet(99.39, 0, -28.98));
   if (k == 274) return(xsVectorSet(96.39, 0, -28.84));
   if (k == 275) return(xsVectorSet(93.39, 0, -28.72));
   if (k == 276) return(xsVectorSet(90.40, 0, -28.47));
   if (k == 277) return(xsVectorSet(87.43, 0, -28.10));
   if (k == 278) return(xsVectorSet(84.43, 0, -27.87));
   if (k == 279) return(xsVectorSet(81.45, 0, -27.53));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(78.51, 0, -26.98));
   if (k == 281) return(xsVectorSet(75.87, 0, -26.28));
   if (k == 282) return(xsVectorSet(73.98, 0, -25.65));
   if (k == 283) return(xsVectorSet(73.13, 0, -25.32));
   if (k == 284) return(xsVectorSet(72.94, 0, -25.24));
   if (k == 285) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 286) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 287) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 288) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 289) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 290) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 291) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 292) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 293) return(xsVectorSet(72.93, 0, -25.24));
   if (k == 294) return(xsVectorSet(72.69, 0, -25.14));
   if (k == 295) return(xsVectorSet(71.76, 0, -24.75));
   if (k == 296) return(xsVectorSet(69.85, 0, -23.90));
   if (k == 297) return(xsVectorSet(67.30, 0, -22.75));
   if (k == 298) return(xsVectorSet(64.53, 0, -21.61));
   if (k == 299) return(xsVectorSet(61.67, 0, -20.72));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose_5(int k = 0)
{
   if (k < 20) return(nose_5_0(k));
   if (k < 40) return(nose_5_1(k));
   if (k < 60) return(nose_5_2(k));
   if (k < 80) return(nose_5_3(k));
   if (k < 100) return(nose_5_4(k));
   if (k < 120) return(nose_5_5(k));
   if (k < 140) return(nose_5_6(k));
   if (k < 160) return(nose_5_7(k));
   if (k < 180) return(nose_5_8(k));
   if (k < 200) return(nose_5_9(k));
   if (k < 220) return(nose_5_10(k));
   if (k < 240) return(nose_5_11(k));
   if (k < 260) return(nose_5_12(k));
   if (k < 280) return(nose_5_13(k));
   if (k < 300) return(nose_5_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector nose(int v = 0, int k = 0)
{
   if (v == 0) return(nose_0(k));
   if (v == 1) return(nose_1(k));
   if (v == 2) return(nose_2(k));
   if (v == 3) return(nose_3(k));
   if (v == 4) return(nose_4(k));
   if (v == 5) return(nose_5(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_0_2(int k = 0)
{
   if (k == 55) return(xsVectorSet(-13.05, 0.32, -59.63));
   if (k == 56) return(xsVectorSet(-10.34, 0.29, -58.84));
   if (k == 57) return(xsVectorSet(-7.40, 0.08, -59.07));
   if (k == 58) return(xsVectorSet(-4.55, -0.17, -59.78));
   if (k == 59) return(xsVectorSet(-1.84, -0.41, -60.12));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_0_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(0.69, -0.45, -59.42));
   if (k == 61) return(xsVectorSet(2.65, -0.33, -57.47));
   if (k == 62) return(xsVectorSet(3.67, -0.16, -54.73));
   if (k == 63) return(xsVectorSet(4.04, 0.03, -51.77));
   if (k == 64) return(xsVectorSet(4.35, 0.14, -48.83));
   if (k == 65) return(xsVectorSet(5.09, 0.10, -45.95));
   if (k == 66) return(xsVectorSet(6.23, 0.01, -43.18));
   if (k == 67) return(xsVectorSet(7.47, -0.04, -40.45));
   if (k == 68) return(xsVectorSet(8.61, -0.03, -37.68));
   if (k == 69) return(xsVectorSet(9.63, 0, -34.86));
   if (k == 70) return(xsVectorSet(10.63, 0.06, -32.03));
   if (k == 71) return(xsVectorSet(11.77, 0.12, -29.28));
   if (k == 72) return(xsVectorSet(13.22, 0.19, -26.73));
   if (k == 73) return(xsVectorSet(15.17, 0.16, -24.53));
   if (k == 74) return(xsVectorSet(17.56, 0.09, -22.76));
   if (k == 75) return(xsVectorSet(20.17, 0.05, -21.29));
   if (k == 76) return(xsVectorSet(22.87, 0.07, -19.99));
   if (k == 77) return(xsVectorSet(25.62, 0.14, -18.90));
   if (k == 78) return(xsVectorSet(28.47, 0.21, -18.23));
   if (k == 79) return(xsVectorSet(31.37, 0.22, -18.23));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_0_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(34.22, 0.14, -18.99));
   if (k == 81) return(xsVectorSet(36.90, 0.05, -20.32));
   if (k == 82) return(xsVectorSet(39.45, -0.06, -21.87));
   if (k == 83) return(xsVectorSet(42.04, -0.17, -23.30));
   if (k == 84) return(xsVectorSet(44.78, -0.22, -24.26));
   if (k == 85) return(xsVectorSet(47.69, -0.20, -24.50));
   if (k == 86) return(xsVectorSet(50.61, -0.12, -24.01));
   if (k == 87) return(xsVectorSet(53.43, 0, -23.02));
   if (k == 88) return(xsVectorSet(56.15, 0.23, -21.96));
   if (k == 89) return(xsVectorSet(58.91, 0.32, -21.45));
   if (k == 90) return(xsVectorSet(61.75, 0.20, -21.98));
   if (k == 91) return(xsVectorSet(64.42, 0.07, -23.30));
   if (k == 92) return(xsVectorSet(66.92, -0.03, -24.94));
   if (k == 93) return(xsVectorSet(69.45, -0.09, -26.54));
   if (k == 94) return(xsVectorSet(72.11, -0.11, -27.88));
   if (k == 95) return(xsVectorSet(74.91, -0.10, -28.87));
   if (k == 96) return(xsVectorSet(77.83, -0.08, -29.50));
   if (k == 97) return(xsVectorSet(80.81, -0.05, -29.82));
   if (k == 98) return(xsVectorSet(83.80, -0.02, -29.93));
   if (k == 99) return(xsVectorSet(86.80, 0, -29.94));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_0_5(int k = 0)
{
   if (k == 100) return(xsVectorSet(89.80, 0, -29.93));
   if (k == 101) return(xsVectorSet(92.80, 0, -29.93));
   if (k == 102) return(xsVectorSet(95.80, -0.01, -29.93));
   if (k == 103) return(xsVectorSet(98.80, 0.03, -29.89));
   if (k == 104) return(xsVectorSet(101.79, 0.07, -29.92));
   if (k == 105) return(xsVectorSet(104.78, 0.02, -30.18));
   if (k == 106) return(xsVectorSet(107.75, -0.02, -30.57));
   if (k == 107) return(xsVectorSet(110.73, -0.03, -30.92));
   if (k == 108) return(xsVectorSet(113.71, -0.03, -31.16));
   if (k == 109) return(xsVectorSet(116.71, -0.02, -31.29));
   if (k == 110) return(xsVectorSet(119.71, -0.01, -31.35));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_0_9(int k = 0)
{
   if (k == 181) return(xsVectorSet(121.74, 0, -28.62));
   if (k == 182) return(xsVectorSet(118.74, 0.02, -28.69));
   if (k == 183) return(xsVectorSet(115.74, 0.03, -28.70));
   if (k == 184) return(xsVectorSet(112.74, 0.01, -28.60));
   if (k == 185) return(xsVectorSet(109.75, -0.01, -28.45));
   if (k == 186) return(xsVectorSet(106.75, -0.02, -28.32));
   if (k == 187) return(xsVectorSet(103.75, -0.02, -28.25));
   if (k == 188) return(xsVectorSet(100.75, 0, -28.25));
   if (k == 189) return(xsVectorSet(97.76, 0.06, -28.30));
   if (k == 190) return(xsVectorSet(94.77, 0.08, -28.19));
   if (k == 191) return(xsVectorSet(91.81, 0.04, -27.79));
   if (k == 192) return(xsVectorSet(88.86, 0, -27.21));
   if (k == 193) return(xsVectorSet(85.92, -0.01, -26.61));
   if (k == 194) return(xsVectorSet(82.98, 0.04, -26.04));
   if (k == 195) return(xsVectorSet(80.07, 0.09, -25.38));
   if (k == 196) return(xsVectorSet(77.24, 0.05, -24.43));
   if (k == 197) return(xsVectorSet(74.47, 0, -23.26));
   if (k == 198) return(xsVectorSet(71.72, -0.04, -22.07));
   if (k == 199) return(xsVectorSet(68.93, -0.07, -21.00));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_0_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(66.07, -0.09, -20.16));
   if (k == 201) return(xsVectorSet(63.34, -0.08, -19.65));
   if (k == 202) return(xsVectorSet(61.26, -0.06, -19.42));
   if (k == 203) return(xsVectorSet(60.24, -0.04, -19.36));
   if (k == 204) return(xsVectorSet(59.98, -0.04, -19.35));
   if (k == 205) return(xsVectorSet(59.97, -0.04, -19.35));
   if (k == 206) return(xsVectorSet(59.97, -0.04, -19.35));
   if (k == 207) return(xsVectorSet(59.97, -0.04, -19.35));
   if (k == 208) return(xsVectorSet(59.97, -0.04, -19.35));
   if (k == 209) return(xsVectorSet(59.97, -0.04, -19.35));
   if (k == 210) return(xsVectorSet(59.97, -0.04, -19.35));
   if (k == 211) return(xsVectorSet(59.97, -0.04, -19.35));
   if (k == 212) return(xsVectorSet(59.97, -0.04, -19.35));
   if (k == 213) return(xsVectorSet(59.96, -0.04, -19.35));
   if (k == 214) return(xsVectorSet(59.76, -0.04, -19.34));
   if (k == 215) return(xsVectorSet(58.86, -0.02, -19.31));
   if (k == 216) return(xsVectorSet(56.88, 0.01, -19.27));
   if (k == 217) return(xsVectorSet(54.14, 0.05, -19.21));
   if (k == 218) return(xsVectorSet(51.17, 0.07, -19.02));
   if (k == 219) return(xsVectorSet(48.20, 0.06, -18.61));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_0_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(45.27, 0.02, -17.98));
   if (k == 221) return(xsVectorSet(42.36, -0.02, -17.24));
   if (k == 222) return(xsVectorSet(39.46, -0.06, -16.54));
   if (k == 223) return(xsVectorSet(36.52, -0.10, -16.03));
   if (k == 224) return(xsVectorSet(33.55, -0.12, -15.84));
   if (k == 225) return(xsVectorSet(30.59, -0.13, -16.07));
   if (k == 226) return(xsVectorSet(27.69, -0.11, -16.74));
   if (k == 227) return(xsVectorSet(24.91, -0.08, -17.82));
   if (k == 228) return(xsVectorSet(22.24, -0.05, -19.17));
   if (k == 229) return(xsVectorSet(19.66, -0.04, -20.70));
   if (k == 230) return(xsVectorSet(17.17, -0.06, -22.36));
   if (k == 231) return(xsVectorSet(14.79, -0.08, -24.18));
   if (k == 232) return(xsVectorSet(12.61, -0.10, -26.20));
   if (k == 233) return(xsVectorSet(10.67, -0.10, -28.47));
   if (k == 234) return(xsVectorSet(9.03, -0.08, -30.96));
   if (k == 235) return(xsVectorSet(7.64, -0.05, -33.61));
   if (k == 236) return(xsVectorSet(6.44, -0.03, -36.36));
   if (k == 237) return(xsVectorSet(5.37, -0.04, -39.16));
   if (k == 238) return(xsVectorSet(4.43, -0.06, -42.00));
   if (k == 239) return(xsVectorSet(3.68, -0.08, -44.90));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_0_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(3.19, -0.05, -47.85));
   if (k == 241) return(xsVectorSet(2.91, 0.01, -50.83));
   if (k == 242) return(xsVectorSet(2.66, 0.13, -53.79));
   if (k == 243) return(xsVectorSet(2.14, 0.42, -56.48));
   if (k == 244) return(xsVectorSet(0.83, 0.54, -58.61));
   if (k == 245) return(xsVectorSet(-1.62, 0.36, -59.74));
   if (k == 246) return(xsVectorSet(-4.55, 0.09, -59.61));
   if (k == 247) return(xsVectorSet(-7.40, -0.19, -58.94));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_0(int k = 0)
{
   if (k < 20) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 40) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 60) return(tail_0_2(k));
   if (k < 80) return(tail_0_3(k));
   if (k < 100) return(tail_0_4(k));
   if (k < 120) return(tail_0_5(k));
   if (k < 140) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 160) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 180) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 200) return(tail_0_9(k));
   if (k < 220) return(tail_0_10(k));
   if (k < 240) return(tail_0_11(k));
   if (k < 260) return(tail_0_12(k));
   if (k < 280) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 300) return(xsVectorSet(0.0, -1.0, 0.0));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(-3.37, 0.15, -3.65));
   if (k == 1) return(xsVectorSet(-3.98, 0.13, -3.82));
   if (k == 2) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 3) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 4) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 5) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 6) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 7) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 8) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 9) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 10) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 11) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 12) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 13) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 14) return(xsVectorSet(-4.08, 0.13, -3.84));
   if (k == 15) return(xsVectorSet(-4.12, 0.13, -3.85));
   if (k == 16) return(xsVectorSet(-4.54, 0.11, -3.94));
   if (k == 17) return(xsVectorSet(-5.86, 0.05, -4.18));
   if (k == 18) return(xsVectorSet(-8.16, -0.15, -4.46));
   if (k == 19) return(xsVectorSet(-10.36, -0.71, -4.86));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(-11.92, -0.85, -5.95));
   if (k == 21) return(xsVectorSet(-12.07, -0.47, -8.39));
   if (k == 22) return(xsVectorSet(-10.44, -0.19, -10.77));
   if (k == 23) return(xsVectorSet(-8.11, -0.05, -12.62));
   if (k == 24) return(xsVectorSet(-5.59, 0.01, -14.25));
   if (k == 25) return(xsVectorSet(-3.07, 0.02, -15.88));
   if (k == 26) return(xsVectorSet(-0.59, 0.02, -17.56));
   if (k == 27) return(xsVectorSet(1.85, -0.01, -19.31));
   if (k == 28) return(xsVectorSet(4.30, -0.06, -21.03));
   if (k == 29) return(xsVectorSet(6.83, -0.13, -22.59));
   if (k == 30) return(xsVectorSet(9.52, -0.19, -23.78));
   if (k == 31) return(xsVectorSet(12.37, -0.22, -24.38));
   if (k == 32) return(xsVectorSet(15.28, -0.20, -24.25));
   if (k == 33) return(xsVectorSet(18.11, -0.15, -23.41));
   if (k == 34) return(xsVectorSet(20.75, -0.05, -22.02));
   if (k == 35) return(xsVectorSet(23.26, 0.09, -20.40));
   if (k == 36) return(xsVectorSet(25.79, 0.22, -18.97));
   if (k == 37) return(xsVectorSet(28.56, 0.25, -18.17));
   if (k == 38) return(xsVectorSet(31.47, 0.21, -18.21));
   if (k == 39) return(xsVectorSet(34.30, 0.14, -19.03));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(36.97, 0.04, -20.37));
   if (k == 41) return(xsVectorSet(39.53, -0.06, -21.93));
   if (k == 42) return(xsVectorSet(42.12, -0.17, -23.35));
   if (k == 43) return(xsVectorSet(44.87, -0.22, -24.28));
   if (k == 44) return(xsVectorSet(47.78, -0.20, -24.49));
   if (k == 45) return(xsVectorSet(50.70, -0.12, -23.98));
   if (k == 46) return(xsVectorSet(53.52, 0.01, -22.99));
   if (k == 47) return(xsVectorSet(56.23, 0.23, -21.93));
   if (k == 48) return(xsVectorSet(58.99, 0.32, -21.45));
   if (k == 49) return(xsVectorSet(61.84, 0.20, -22.01));
   if (k == 50) return(xsVectorSet(64.50, 0.06, -23.35));
   if (k == 51) return(xsVectorSet(67.00, -0.04, -24.99));
   if (k == 52) return(xsVectorSet(69.53, -0.09, -26.58));
   if (k == 53) return(xsVectorSet(72.19, -0.11, -27.92));
   if (k == 54) return(xsVectorSet(75.00, -0.10, -28.90));
   if (k == 55) return(xsVectorSet(77.92, -0.08, -29.52));
   if (k == 56) return(xsVectorSet(80.90, -0.05, -29.83));
   if (k == 57) return(xsVectorSet(83.90, -0.02, -29.93));
   if (k == 58) return(xsVectorSet(86.90, 0, -29.94));
   if (k == 59) return(xsVectorSet(89.90, 0, -29.93));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(92.90, 0, -29.93));
   if (k == 61) return(xsVectorSet(95.90, -0.01, -29.93));
   if (k == 62) return(xsVectorSet(98.89, 0.03, -29.89));
   if (k == 63) return(xsVectorSet(101.88, 0.07, -29.92));
   if (k == 64) return(xsVectorSet(104.87, 0.02, -30.19));
   if (k == 65) return(xsVectorSet(107.84, -0.02, -30.58));
   if (k == 66) return(xsVectorSet(110.82, -0.03, -30.93));
   if (k == 67) return(xsVectorSet(113.81, -0.03, -31.17));
   if (k == 68) return(xsVectorSet(116.80, -0.02, -31.30));
   if (k == 69) return(xsVectorSet(119.80, -0.01, -31.36));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_5(int k = 0)
{
   if (k == 112) return(xsVectorSet(120.99, 0, -28.64));
   if (k == 113) return(xsVectorSet(117.99, 0.03, -28.70));
   if (k == 114) return(xsVectorSet(114.99, 0.03, -28.69));
   if (k == 115) return(xsVectorSet(111.99, 0, -28.56));
   if (k == 116) return(xsVectorSet(109.00, -0.01, -28.41));
   if (k == 117) return(xsVectorSet(106.00, -0.02, -28.29));
   if (k == 118) return(xsVectorSet(103.00, -0.02, -28.24));
   if (k == 119) return(xsVectorSet(100.00, 0.01, -28.27));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_6(int k = 0)
{
   if (k == 120) return(xsVectorSet(97.01, 0.07, -28.29));
   if (k == 121) return(xsVectorSet(94.03, 0.08, -28.12));
   if (k == 122) return(xsVectorSet(91.07, 0.03, -27.66));
   if (k == 123) return(xsVectorSet(88.13, -0.01, -27.06));
   if (k == 124) return(xsVectorSet(85.19, 0, -26.47));
   if (k == 125) return(xsVectorSet(82.25, 0.06, -25.89));
   if (k == 126) return(xsVectorSet(79.36, 0.09, -25.17));
   if (k == 127) return(xsVectorSet(76.54, 0.04, -24.15));
   if (k == 128) return(xsVectorSet(73.79, -0.02, -22.96));
   if (k == 129) return(xsVectorSet(71.03, -0.05, -21.79));
   if (k == 130) return(xsVectorSet(68.22, -0.08, -20.77));
   if (k == 131) return(xsVectorSet(65.34, -0.09, -20.00));
   if (k == 132) return(xsVectorSet(62.39, -0.07, -19.53));
   if (k == 133) return(xsVectorSet(59.40, -0.03, -19.32));
   if (k == 134) return(xsVectorSet(56.40, 0.02, -19.26));
   if (k == 135) return(xsVectorSet(53.40, 0.05, -19.18));
   if (k == 136) return(xsVectorSet(50.42, 0.07, -18.94));
   if (k == 137) return(xsVectorSet(47.47, 0.05, -18.47));
   if (k == 138) return(xsVectorSet(44.54, 0.01, -17.80));
   if (k == 139) return(xsVectorSet(41.64, -0.03, -17.05));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_7(int k = 0)
{
   if (k == 140) return(xsVectorSet(38.72, -0.07, -16.38));
   if (k == 141) return(xsVectorSet(35.78, -0.11, -15.94));
   if (k == 142) return(xsVectorSet(32.81, -0.12, -15.86));
   if (k == 143) return(xsVectorSet(29.86, -0.12, -16.20));
   if (k == 144) return(xsVectorSet(26.98, -0.10, -16.98));
   if (k == 145) return(xsVectorSet(24.23, -0.07, -18.13));
   if (k == 146) return(xsVectorSet(21.58, -0.04, -19.54));
   if (k == 147) return(xsVectorSet(19.03, -0.04, -21.10));
   if (k == 148) return(xsVectorSet(16.56, -0.06, -22.80));
   if (k == 149) return(xsVectorSet(14.23, -0.09, -24.66));
   if (k == 150) return(xsVectorSet(12.10, -0.10, -26.75));
   if (k == 151) return(xsVectorSet(10.23, -0.10, -29.07));
   if (k == 152) return(xsVectorSet(8.66, -0.07, -31.61));
   if (k == 153) return(xsVectorSet(7.33, -0.04, -34.29));
   if (k == 154) return(xsVectorSet(6.16, -0.03, -37.06));
   if (k == 155) return(xsVectorSet(5.12, -0.04, -39.87));
   if (k == 156) return(xsVectorSet(4.22, -0.07, -42.72));
   if (k == 157) return(xsVectorSet(3.53, -0.07, -45.63));
   if (k == 158) return(xsVectorSet(3.10, -0.04, -48.59));
   if (k == 159) return(xsVectorSet(2.86, 0.03, -51.58));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(2.57, 0.18, -54.51));
   if (k == 161) return(xsVectorSet(1.91, 0.49, -57.07));
   if (k == 162) return(xsVectorSet(0.31, 0.51, -59.02));
   if (k == 163) return(xsVectorSet(-2.34, 0.29, -59.81));
   if (k == 164) return(xsVectorSet(-5.27, 0.02, -59.45));
   if (k == 165) return(xsVectorSet(-8.10, -0.24, -58.80));
   if (k == 171) return(xsVectorSet(-13.65, 0.30, -59.98));
   if (k == 172) return(xsVectorSet(-11.06, 0.32, -58.94));
   if (k == 173) return(xsVectorSet(-8.14, 0.14, -58.94));
   if (k == 174) return(xsVectorSet(-5.25, -0.10, -59.60));
   if (k == 175) return(xsVectorSet(-2.50, -0.37, -60.11));
   if (k == 176) return(xsVectorSet(0.09, -0.46, -59.72));
   if (k == 177) return(xsVectorSet(2.24, -0.36, -58.05));
   if (k == 178) return(xsVectorSet(3.50, -0.20, -55.45));
   if (k == 179) return(xsVectorSet(3.98, -0.01, -52.51));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(4.24, 0.13, -49.56));
   if (k == 181) return(xsVectorSet(4.86, 0.12, -46.66));
   if (k == 182) return(xsVectorSet(5.93, 0.03, -43.86));
   if (k == 183) return(xsVectorSet(7.17, -0.03, -41.13));
   if (k == 184) return(xsVectorSet(8.34, -0.04, -38.38));
   if (k == 185) return(xsVectorSet(9.38, -0.01, -35.56));
   if (k == 186) return(xsVectorSet(10.37, 0.04, -32.74));
   if (k == 187) return(xsVectorSet(11.46, 0.10, -29.96));
   if (k == 188) return(xsVectorSet(12.81, 0.18, -27.34));
   if (k == 189) return(xsVectorSet(14.63, 0.18, -25.04));
   if (k == 190) return(xsVectorSet(16.93, 0.10, -23.16));
   if (k == 191) return(xsVectorSet(19.49, 0.05, -21.64));
   if (k == 192) return(xsVectorSet(21.88, 0.05, -20.44));
   if (k == 193) return(xsVectorSet(23.58, 0.08, -19.68));
   if (k == 194) return(xsVectorSet(24.31, 0.11, -19.38));
   if (k == 195) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 196) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 197) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 198) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 199) return(xsVectorSet(24.46, 0.11, -19.32));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 201) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 202) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 203) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 204) return(xsVectorSet(24.46, 0.11, -19.32));
   if (k == 205) return(xsVectorSet(24.47, 0.11, -19.31));
   if (k == 206) return(xsVectorSet(24.77, 0.12, -19.20));
   if (k == 207) return(xsVectorSet(25.83, 0.15, -18.83));
   if (k == 208) return(xsVectorSet(27.91, 0.20, -18.31));
   if (k == 209) return(xsVectorSet(30.65, 0.23, -18.15));
   if (k == 210) return(xsVectorSet(33.52, 0.17, -18.74));
   if (k == 211) return(xsVectorSet(36.24, 0.07, -19.95));
   if (k == 212) return(xsVectorSet(38.82, -0.03, -21.48));
   if (k == 213) return(xsVectorSet(41.38, -0.15, -22.98));
   if (k == 214) return(xsVectorSet(44.08, -0.22, -24.08));
   if (k == 215) return(xsVectorSet(46.95, -0.21, -24.51));
   if (k == 216) return(xsVectorSet(49.89, -0.14, -24.19));
   if (k == 217) return(xsVectorSet(52.74, -0.04, -23.30));
   if (k == 218) return(xsVectorSet(55.48, 0.16, -22.20));
   if (k == 219) return(xsVectorSet(58.20, 0.32, -21.49));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(61.05, 0.24, -21.75));
   if (k == 221) return(xsVectorSet(63.77, 0.10, -22.92));
   if (k == 222) return(xsVectorSet(66.30, -0.01, -24.53));
   if (k == 223) return(xsVectorSet(68.81, -0.08, -26.16));
   if (k == 224) return(xsVectorSet(71.43, -0.11, -27.57));
   if (k == 225) return(xsVectorSet(74.20, -0.11, -28.66));
   if (k == 226) return(xsVectorSet(77.09, -0.09, -29.38));
   if (k == 227) return(xsVectorSet(80.06, -0.06, -29.77));
   if (k == 228) return(xsVectorSet(83.05, -0.03, -29.92));
   if (k == 229) return(xsVectorSet(86.05, 0, -29.94));
   if (k == 230) return(xsVectorSet(89.05, 0, -29.93));
   if (k == 231) return(xsVectorSet(92.05, 0, -29.93));
   if (k == 232) return(xsVectorSet(95.05, -0.01, -29.93));
   if (k == 233) return(xsVectorSet(98.05, 0.01, -29.90));
   if (k == 234) return(xsVectorSet(101.04, 0.07, -29.89));
   if (k == 235) return(xsVectorSet(104.03, 0.04, -30.10));
   if (k == 236) return(xsVectorSet(107.01, -0.01, -30.47));
   if (k == 237) return(xsVectorSet(109.98, -0.03, -30.84));
   if (k == 238) return(xsVectorSet(112.97, -0.03, -31.11));
   if (k == 239) return(xsVectorSet(115.96, -0.02, -31.27));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(118.96, -0.01, -31.34));
   if (k == 241) return(xsVectorSet(121.96, 0, -31.37));
   if (k == 254) return(xsVectorSet(121.74, 0, -28.62));
   if (k == 255) return(xsVectorSet(118.74, 0.02, -28.69));
   if (k == 256) return(xsVectorSet(115.74, 0.03, -28.70));
   if (k == 257) return(xsVectorSet(112.74, 0.01, -28.60));
   if (k == 258) return(xsVectorSet(109.75, -0.01, -28.45));
   if (k == 259) return(xsVectorSet(106.75, -0.02, -28.32));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_13(int k = 0)
{
   if (k == 260) return(xsVectorSet(103.75, -0.02, -28.25));
   if (k == 261) return(xsVectorSet(100.75, 0, -28.25));
   if (k == 262) return(xsVectorSet(97.76, 0.06, -28.30));
   if (k == 263) return(xsVectorSet(94.77, 0.08, -28.19));
   if (k == 264) return(xsVectorSet(91.81, 0.04, -27.79));
   if (k == 265) return(xsVectorSet(88.86, 0, -27.21));
   if (k == 266) return(xsVectorSet(85.92, -0.01, -26.61));
   if (k == 267) return(xsVectorSet(82.98, 0.04, -26.04));
   if (k == 268) return(xsVectorSet(80.07, 0.09, -25.38));
   if (k == 269) return(xsVectorSet(77.24, 0.05, -24.43));
   if (k == 270) return(xsVectorSet(74.47, 0, -23.26));
   if (k == 271) return(xsVectorSet(71.72, -0.04, -22.07));
   if (k == 272) return(xsVectorSet(68.93, -0.07, -21.00));
   if (k == 273) return(xsVectorSet(66.07, -0.09, -20.16));
   if (k == 274) return(xsVectorSet(63.13, -0.08, -19.62));
   if (k == 275) return(xsVectorSet(60.15, -0.04, -19.35));
   if (k == 276) return(xsVectorSet(57.15, 0, -19.27));
   if (k == 277) return(xsVectorSet(54.15, 0.04, -19.20));
   if (k == 278) return(xsVectorSet(51.17, 0.06, -19.01));
   if (k == 279) return(xsVectorSet(48.20, 0.05, -18.61));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(45.26, 0.01, -18.02));
   if (k == 281) return(xsVectorSet(42.34, -0.02, -17.34));
   if (k == 282) return(xsVectorSet(39.40, -0.02, -16.71));
   if (k == 283) return(xsVectorSet(36.46, 0.03, -16.16));
   if (k == 284) return(xsVectorSet(33.56, 0.16, -15.56));
   if (k == 285) return(xsVectorSet(30.85, 0.25, -14.57));
   if (k == 286) return(xsVectorSet(28.51, 0.23, -12.88));
   if (k == 287) return(xsVectorSet(26.70, 0.11, -10.54));
   if (k == 288) return(xsVectorSet(25.30, -0.05, -7.90));
   if (k == 289) return(xsVectorSet(23.89, -0.21, -5.33));
   if (k == 290) return(xsVectorSet(22.03, -0.23, -3.12));
   if (k == 291) return(xsVectorSet(19.58, -0.04, -1.46));
   if (k == 292) return(xsVectorSet(16.93, -0.07, -0.08));
   if (k == 293) return(xsVectorSet(14.28, -0.22, 1.14));
   if (k == 294) return(xsVectorSet(11.44, -0.21, 1.74));
   if (k == 295) return(xsVectorSet(8.50, -0.17, 1.60));
   if (k == 296) return(xsVectorSet(5.65, -0.14, 0.81));
   if (k == 297) return(xsVectorSet(2.95, -0.05, -0.47));
   if (k == 298) return(xsVectorSet(0.42, 0.10, -1.96));
   if (k == 299) return(xsVectorSet(-1.83, 0.17, -3.10));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_1(int k = 0)
{
   if (k < 20) return(tail_1_0(k));
   if (k < 40) return(tail_1_1(k));
   if (k < 60) return(tail_1_2(k));
   if (k < 80) return(tail_1_3(k));
   if (k < 100) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 120) return(tail_1_5(k));
   if (k < 140) return(tail_1_6(k));
   if (k < 160) return(tail_1_7(k));
   if (k < 180) return(tail_1_8(k));
   if (k < 200) return(tail_1_9(k));
   if (k < 220) return(tail_1_10(k));
   if (k < 240) return(tail_1_11(k));
   if (k < 260) return(tail_1_12(k));
   if (k < 280) return(tail_1_13(k));
   if (k < 300) return(tail_1_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(-9.22, -0.10, -11.82));
   if (k == 1) return(xsVectorSet(-8.93, -0.09, -12.03));
   if (k == 2) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 3) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 4) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 5) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 6) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 7) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 8) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 9) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 10) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 11) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 12) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 13) return(xsVectorSet(-8.91, -0.09, -12.05));
   if (k == 14) return(xsVectorSet(-8.81, -0.08, -12.13));
   if (k == 15) return(xsVectorSet(-8.21, -0.05, -12.55));
   if (k == 16) return(xsVectorSet(-6.72, -0.01, -13.53));
   if (k == 17) return(xsVectorSet(-4.50, 0.02, -14.95));
   if (k == 18) return(xsVectorSet(-2.01, 0.02, -16.58));
   if (k == 19) return(xsVectorSet(0.45, 0.01, -18.30));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(2.88, -0.03, -20.05));
   if (k == 21) return(xsVectorSet(5.35, -0.09, -21.72));
   if (k == 22) return(xsVectorSet(7.94, -0.16, -23.15));
   if (k == 23) return(xsVectorSet(10.71, -0.20, -24.11));
   if (k == 24) return(xsVectorSet(13.60, -0.21, -24.42));
   if (k == 25) return(xsVectorSet(16.50, -0.18, -23.98));
   if (k == 26) return(xsVectorSet(19.25, -0.11, -22.87));
   if (k == 27) return(xsVectorSet(21.82, 0, -21.34));
   if (k == 28) return(xsVectorSet(24.31, 0.16, -19.74));
   if (k == 29) return(xsVectorSet(26.94, 0.24, -18.54));
   if (k == 30) return(xsVectorSet(29.79, 0.24, -18.08));
   if (k == 31) return(xsVectorSet(32.68, 0.18, -18.47));
   if (k == 32) return(xsVectorSet(35.45, 0.10, -19.55));
   if (k == 33) return(xsVectorSet(38.06, 0, -21.03));
   if (k == 34) return(xsVectorSet(40.61, -0.11, -22.57));
   if (k == 35) return(xsVectorSet(43.26, -0.20, -23.82));
   if (k == 36) return(xsVectorSet(46.09, -0.22, -24.46));
   if (k == 37) return(xsVectorSet(49.02, -0.17, -24.35));
   if (k == 38) return(xsVectorSet(51.91, -0.07, -23.60));
   if (k == 39) return(xsVectorSet(54.68, 0.09, -22.51));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(57.38, 0.31, -21.62));
   if (k == 41) return(xsVectorSet(60.21, 0.28, -21.56));
   if (k == 42) return(xsVectorSet(62.99, 0.14, -22.51));
   if (k == 43) return(xsVectorSet(65.57, 0.01, -24.03));
   if (k == 44) return(xsVectorSet(68.06, -0.07, -25.69));
   if (k == 45) return(xsVectorSet(70.64, -0.10, -27.19));
   if (k == 46) return(xsVectorSet(73.36, -0.11, -28.38));
   if (k == 47) return(xsVectorSet(76.23, -0.09, -29.20));
   if (k == 48) return(xsVectorSet(79.18, -0.07, -29.68));
   if (k == 49) return(xsVectorSet(82.17, -0.04, -29.89));
   if (k == 50) return(xsVectorSet(85.17, -0.01, -29.94));
   if (k == 51) return(xsVectorSet(88.17, 0, -29.93));
   if (k == 52) return(xsVectorSet(91.17, 0, -29.93));
   if (k == 53) return(xsVectorSet(94.17, -0.01, -29.93));
   if (k == 54) return(xsVectorSet(97.17, 0, -29.91));
   if (k == 55) return(xsVectorSet(100.16, 0.06, -29.88));
   if (k == 56) return(xsVectorSet(103.15, 0.05, -30.01));
   if (k == 57) return(xsVectorSet(106.13, 0, -30.36));
   if (k == 58) return(xsVectorSet(109.10, -0.03, -30.74));
   if (k == 59) return(xsVectorSet(112.08, -0.03, -31.04));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(115.08, -0.02, -31.23));
   if (k == 61) return(xsVectorSet(118.07, -0.01, -31.33));
   if (k == 62) return(xsVectorSet(121.07, -0.01, -31.37));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2_5(int k = 0)
{
   if (k == 115) return(xsVectorSet(120.99, 0, -28.64));
   if (k == 116) return(xsVectorSet(117.99, 0.03, -28.70));
   if (k == 117) return(xsVectorSet(114.99, 0.03, -28.69));
   if (k == 118) return(xsVectorSet(111.99, 0, -28.56));
   if (k == 119) return(xsVectorSet(109.00, -0.01, -28.41));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2_6(int k = 0)
{
   if (k == 120) return(xsVectorSet(106.00, -0.02, -28.29));
   if (k == 121) return(xsVectorSet(103.00, -0.02, -28.24));
   if (k == 122) return(xsVectorSet(100.00, 0.01, -28.27));
   if (k == 123) return(xsVectorSet(97.01, 0.07, -28.29));
   if (k == 124) return(xsVectorSet(94.03, 0.08, -28.12));
   if (k == 125) return(xsVectorSet(91.07, 0.03, -27.66));
   if (k == 126) return(xsVectorSet(88.13, -0.01, -27.06));
   if (k == 127) return(xsVectorSet(85.19, 0, -26.47));
   if (k == 128) return(xsVectorSet(82.25, 0.06, -25.89));
   if (k == 129) return(xsVectorSet(79.36, 0.09, -25.17));
   if (k == 130) return(xsVectorSet(76.54, 0.04, -24.15));
   if (k == 131) return(xsVectorSet(73.79, -0.02, -22.96));
   if (k == 132) return(xsVectorSet(71.03, -0.05, -21.79));
   if (k == 133) return(xsVectorSet(68.22, -0.08, -20.77));
   if (k == 134) return(xsVectorSet(65.34, -0.09, -20.00));
   if (k == 135) return(xsVectorSet(62.39, -0.07, -19.53));
   if (k == 136) return(xsVectorSet(59.40, -0.03, -19.32));
   if (k == 137) return(xsVectorSet(56.40, 0.02, -19.26));
   if (k == 138) return(xsVectorSet(53.40, 0.05, -19.18));
   if (k == 139) return(xsVectorSet(50.42, 0.07, -18.94));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2_7(int k = 0)
{
   if (k == 140) return(xsVectorSet(47.47, 0.05, -18.47));
   if (k == 141) return(xsVectorSet(44.54, 0.01, -17.80));
   if (k == 142) return(xsVectorSet(41.64, -0.03, -17.05));
   if (k == 143) return(xsVectorSet(38.72, -0.07, -16.38));
   if (k == 144) return(xsVectorSet(35.78, -0.11, -15.94));
   if (k == 145) return(xsVectorSet(32.81, -0.12, -15.86));
   if (k == 146) return(xsVectorSet(29.86, -0.12, -16.20));
   if (k == 147) return(xsVectorSet(26.98, -0.10, -16.98));
   if (k == 148) return(xsVectorSet(24.23, -0.07, -18.13));
   if (k == 149) return(xsVectorSet(21.58, -0.04, -19.54));
   if (k == 150) return(xsVectorSet(19.03, -0.04, -21.10));
   if (k == 151) return(xsVectorSet(16.56, -0.06, -22.80));
   if (k == 152) return(xsVectorSet(14.23, -0.09, -24.66));
   if (k == 153) return(xsVectorSet(12.10, -0.10, -26.75));
   if (k == 154) return(xsVectorSet(10.23, -0.10, -29.07));
   if (k == 155) return(xsVectorSet(8.66, -0.07, -31.61));
   if (k == 156) return(xsVectorSet(7.33, -0.04, -34.29));
   if (k == 157) return(xsVectorSet(6.16, -0.03, -37.06));
   if (k == 158) return(xsVectorSet(5.12, -0.04, -39.87));
   if (k == 159) return(xsVectorSet(4.22, -0.07, -42.72));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(3.53, -0.07, -45.63));
   if (k == 161) return(xsVectorSet(3.10, -0.04, -48.59));
   if (k == 162) return(xsVectorSet(2.86, 0.03, -51.58));
   if (k == 163) return(xsVectorSet(2.57, 0.18, -54.51));
   if (k == 164) return(xsVectorSet(1.91, 0.49, -57.07));
   if (k == 165) return(xsVectorSet(0.31, 0.51, -59.02));
   if (k == 166) return(xsVectorSet(-2.34, 0.29, -59.81));
   if (k == 167) return(xsVectorSet(-5.27, 0.02, -59.45));
   if (k == 168) return(xsVectorSet(-8.10, -0.24, -58.80));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2_12(int k = 0)
{
   if (k == 256) return(xsVectorSet(-14.24, 0.28, -60.38));
   if (k == 257) return(xsVectorSet(-11.75, 0.34, -59.10));
   if (k == 258) return(xsVectorSet(-8.88, 0.20, -58.85));
   if (k == 259) return(xsVectorSet(-5.96, -0.04, -59.42));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2_13(int k = 0)
{
   if (k == 260) return(xsVectorSet(-3.17, -0.31, -60.04));
   if (k == 261) return(xsVectorSet(-0.54, -0.46, -59.93));
   if (k == 262) return(xsVectorSet(1.78, -0.40, -58.58));
   if (k == 263) return(xsVectorSet(3.27, -0.24, -56.16));
   if (k == 264) return(xsVectorSet(3.90, -0.06, -53.26));
   if (k == 265) return(xsVectorSet(4.16, 0.11, -50.29));
   if (k == 266) return(xsVectorSet(4.66, 0.14, -47.37));
   if (k == 267) return(xsVectorSet(5.63, 0.05, -44.55));
   if (k == 268) return(xsVectorSet(6.86, -0.02, -41.81));
   if (k == 269) return(xsVectorSet(8.06, -0.04, -39.07));
   if (k == 270) return(xsVectorSet(9.13, -0.02, -36.27));
   if (k == 271) return(xsVectorSet(10.10, 0.03, -33.43));
   if (k == 272) return(xsVectorSet(11.12, 0.09, -30.62));
   if (k == 273) return(xsVectorSet(12.36, 0.19, -27.95));
   if (k == 274) return(xsVectorSet(14.05, 0.22, -25.61));
   if (k == 275) return(xsVectorSet(16.37, 0.06, -23.75));
   if (k == 276) return(xsVectorSet(18.89, -0.14, -22.19));
   if (k == 277) return(xsVectorSet(21.18, -0.21, -20.40));
   if (k == 278) return(xsVectorSet(23.00, -0.19, -18.11));
   if (k == 279) return(xsVectorSet(24.24, -0.16, -15.43));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(24.92, -0.16, -12.56));
   if (k == 281) return(xsVectorSet(25.05, -0.21, -9.63));
   if (k == 282) return(xsVectorSet(24.52, -0.27, -6.81));
   if (k == 283) return(xsVectorSet(23.21, -0.29, -4.29));
   if (k == 284) return(xsVectorSet(21.07, -0.17, -2.31));
   if (k == 285) return(xsVectorSet(18.46, 0.01, -0.87));
   if (k == 286) return(xsVectorSet(15.82, -0.15, 0.49));
   if (k == 287) return(xsVectorSet(13.10, -0.23, 1.49));
   if (k == 288) return(xsVectorSet(10.19, -0.19, 1.77));
   if (k == 289) return(xsVectorSet(7.28, -0.16, 1.34));
   if (k == 290) return(xsVectorSet(4.49, -0.11, 0.32));
   if (k == 291) return(xsVectorSet(1.86, 0.01, -1.11));
   if (k == 292) return(xsVectorSet(-0.71, 0.15, -2.58));
   if (k == 293) return(xsVectorSet(-3.45, 0.15, -3.67));
   if (k == 294) return(xsVectorSet(-6.38, 0.02, -4.25));
   if (k == 295) return(xsVectorSet(-9.18, -0.33, -4.60));
   if (k == 296) return(xsVectorSet(-11.08, -0.89, -5.15));
   if (k == 297) return(xsVectorSet(-12.25, -0.70, -6.88));
   if (k == 298) return(xsVectorSet(-11.60, -0.34, -9.36));
   if (k == 299) return(xsVectorSet(-10.15, -0.16, -11.04));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_2(int k = 0)
{
   if (k < 20) return(tail_2_0(k));
   if (k < 40) return(tail_2_1(k));
   if (k < 60) return(tail_2_2(k));
   if (k < 80) return(tail_2_3(k));
   if (k < 100) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 120) return(tail_2_5(k));
   if (k < 140) return(tail_2_6(k));
   if (k < 160) return(tail_2_7(k));
   if (k < 180) return(tail_2_8(k));
   if (k < 200) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 220) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 240) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 260) return(tail_2_12(k));
   if (k < 280) return(tail_2_13(k));
   if (k < 300) return(tail_2_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 1) return(xsVectorSet(36.58, -0.10, -16.03));
   if (k == 2) return(xsVectorSet(36.45, -0.10, -16.02));
   if (k == 3) return(xsVectorSet(35.71, -0.11, -15.94));
   if (k == 4) return(xsVectorSet(33.92, -0.12, -15.84));
   if (k == 5) return(xsVectorSet(31.30, -0.13, -15.97));
   if (k == 6) return(xsVectorSet(28.41, -0.12, -16.54));
   if (k == 7) return(xsVectorSet(25.59, -0.09, -17.52));
   if (k == 8) return(xsVectorSet(22.89, -0.05, -18.81));
   if (k == 9) return(xsVectorSet(20.30, -0.04, -20.31));
   if (k == 10) return(xsVectorSet(17.78, -0.05, -21.93));
   if (k == 11) return(xsVectorSet(15.37, -0.08, -23.71));
   if (k == 12) return(xsVectorSet(13.13, -0.10, -25.67));
   if (k == 13) return(xsVectorSet(11.13, -0.10, -27.88));
   if (k == 14) return(xsVectorSet(9.41, -0.09, -30.32));
   if (k == 15) return(xsVectorSet(7.97, -0.06, -32.94));
   if (k == 16) return(xsVectorSet(6.73, -0.04, -35.67));
   if (k == 17) return(xsVectorSet(5.63, -0.04, -38.46));
   if (k == 18) return(xsVectorSet(4.65, -0.06, -41.29));
   if (k == 19) return(xsVectorSet(3.84, -0.07, -44.17));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(3.29, -0.06, -47.10));
   if (k == 21) return(xsVectorSet(2.97, -0.01, -50.09));
   if (k == 22) return(xsVectorSet(2.74, 0.09, -53.06));
   if (k == 23) return(xsVectorSet(2.31, 0.34, -55.86));
   if (k == 24) return(xsVectorSet(1.27, 0.54, -58.14));
   if (k == 25) return(xsVectorSet(-0.92, 0.41, -59.59));
   if (k == 26) return(xsVectorSet(-3.81, 0.16, -59.73));
   if (k == 27) return(xsVectorSet(-6.70, -0.12, -59.10));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_2(int k = 0)
{
   if (k == 57) return(xsVectorSet(-14.24, 0.28, -60.37));
   if (k == 58) return(xsVectorSet(-11.75, 0.34, -59.10));
   if (k == 59) return(xsVectorSet(-8.88, 0.20, -58.85));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(-5.96, -0.04, -59.42));
   if (k == 61) return(xsVectorSet(-3.17, -0.31, -60.04));
   if (k == 62) return(xsVectorSet(-0.54, -0.46, -59.93));
   if (k == 63) return(xsVectorSet(1.78, -0.40, -58.58));
   if (k == 64) return(xsVectorSet(3.27, -0.24, -56.16));
   if (k == 65) return(xsVectorSet(3.90, -0.06, -53.26));
   if (k == 66) return(xsVectorSet(4.16, 0.11, -50.29));
   if (k == 67) return(xsVectorSet(4.66, 0.14, -47.37));
   if (k == 68) return(xsVectorSet(5.63, 0.05, -44.55));
   if (k == 69) return(xsVectorSet(6.86, -0.02, -41.82));
   if (k == 70) return(xsVectorSet(8.06, -0.04, -39.07));
   if (k == 71) return(xsVectorSet(9.13, -0.02, -36.27));
   if (k == 72) return(xsVectorSet(10.12, 0.03, -33.44));
   if (k == 73) return(xsVectorSet(11.17, 0.08, -30.64));
   if (k == 74) return(xsVectorSet(12.44, 0.16, -27.97));
   if (k == 75) return(xsVectorSet(14.12, 0.19, -25.58));
   if (k == 76) return(xsVectorSet(16.32, 0.12, -23.59));
   if (k == 77) return(xsVectorSet(18.85, 0.06, -21.99));
   if (k == 78) return(xsVectorSet(21.51, 0.05, -20.62));
   if (k == 79) return(xsVectorSet(24.24, 0.10, -19.41));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(27.04, 0.18, -18.49));
   if (k == 81) return(xsVectorSet(29.92, 0.23, -18.13));
   if (k == 82) return(xsVectorSet(32.81, 0.19, -18.52));
   if (k == 83) return(xsVectorSet(35.58, 0.10, -19.60));
   if (k == 84) return(xsVectorSet(38.18, 0, -21.09));
   if (k == 85) return(xsVectorSet(40.73, -0.12, -22.63));
   if (k == 86) return(xsVectorSet(43.38, -0.21, -23.86));
   if (k == 87) return(xsVectorSet(46.22, -0.22, -24.47));
   if (k == 88) return(xsVectorSet(49.16, -0.16, -24.33));
   if (k == 89) return(xsVectorSet(52.03, -0.07, -23.56));
   if (k == 90) return(xsVectorSet(54.81, 0.10, -22.47));
   if (k == 91) return(xsVectorSet(57.50, 0.31, -21.60));
   if (k == 92) return(xsVectorSet(60.34, 0.27, -21.59));
   if (k == 93) return(xsVectorSet(63.11, 0.13, -22.57));
   if (k == 94) return(xsVectorSet(65.68, 0.01, -24.11));
   if (k == 95) return(xsVectorSet(68.17, -0.07, -25.76));
   if (k == 96) return(xsVectorSet(70.76, -0.10, -27.25));
   if (k == 97) return(xsVectorSet(73.49, -0.11, -28.42));
   if (k == 98) return(xsVectorSet(76.36, -0.09, -29.23));
   if (k == 99) return(xsVectorSet(79.31, -0.07, -29.70));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_5(int k = 0)
{
   if (k == 100) return(xsVectorSet(82.30, -0.04, -29.90));
   if (k == 101) return(xsVectorSet(85.30, -0.01, -29.94));
   if (k == 102) return(xsVectorSet(88.30, 0, -29.93));
   if (k == 103) return(xsVectorSet(91.30, 0, -29.93));
   if (k == 104) return(xsVectorSet(94.30, -0.01, -29.93));
   if (k == 105) return(xsVectorSet(97.30, 0, -29.91));
   if (k == 106) return(xsVectorSet(100.30, 0.06, -29.88));
   if (k == 107) return(xsVectorSet(103.28, 0.05, -30.02));
   if (k == 108) return(xsVectorSet(106.26, 0, -30.37));
   if (k == 109) return(xsVectorSet(109.24, -0.03, -30.76));
   if (k == 110) return(xsVectorSet(112.22, -0.03, -31.06));
   if (k == 111) return(xsVectorSet(115.21, -0.02, -31.24));
   if (k == 112) return(xsVectorSet(118.21, -0.01, -31.33));
   if (k == 113) return(xsVectorSet(121.21, -0.01, -31.37));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_7(int k = 0)
{
   if (k == 142) return(xsVectorSet(121.74, 0, -28.62));
   if (k == 143) return(xsVectorSet(118.74, 0.02, -28.69));
   if (k == 144) return(xsVectorSet(115.74, 0.03, -28.70));
   if (k == 145) return(xsVectorSet(112.74, 0.01, -28.60));
   if (k == 146) return(xsVectorSet(109.75, -0.01, -28.45));
   if (k == 147) return(xsVectorSet(106.75, -0.02, -28.32));
   if (k == 148) return(xsVectorSet(103.75, -0.02, -28.25));
   if (k == 149) return(xsVectorSet(100.75, 0, -28.25));
   if (k == 150) return(xsVectorSet(97.76, 0.06, -28.30));
   if (k == 151) return(xsVectorSet(94.77, 0.08, -28.19));
   if (k == 152) return(xsVectorSet(91.81, 0.04, -27.79));
   if (k == 153) return(xsVectorSet(88.86, 0, -27.21));
   if (k == 154) return(xsVectorSet(85.92, -0.01, -26.61));
   if (k == 155) return(xsVectorSet(82.98, 0.04, -26.04));
   if (k == 156) return(xsVectorSet(80.07, 0.09, -25.38));
   if (k == 157) return(xsVectorSet(77.24, 0.05, -24.43));
   if (k == 158) return(xsVectorSet(74.47, 0, -23.26));
   if (k == 159) return(xsVectorSet(71.87, -0.04, -22.13));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(69.82, -0.06, -21.32));
   if (k == 161) return(xsVectorSet(68.74, -0.07, -20.94));
   if (k == 162) return(xsVectorSet(68.43, -0.08, -20.83));
   if (k == 163) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 164) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 165) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 166) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 167) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 168) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 169) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 170) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 171) return(xsVectorSet(68.41, -0.08, -20.83));
   if (k == 172) return(xsVectorSet(68.27, -0.08, -20.78));
   if (k == 173) return(xsVectorSet(67.51, -0.08, -20.55));
   if (k == 174) return(xsVectorSet(65.73, -0.09, -20.08));
   if (k == 175) return(xsVectorSet(63.11, -0.07, -19.61));
   if (k == 176) return(xsVectorSet(60.15, -0.04, -19.35));
   if (k == 177) return(xsVectorSet(57.15, 0, -19.27));
   if (k == 178) return(xsVectorSet(54.15, 0.04, -19.20));
   if (k == 179) return(xsVectorSet(51.17, 0.06, -19.01));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(48.20, 0.05, -18.61));
   if (k == 181) return(xsVectorSet(45.26, 0.01, -18.02));
   if (k == 182) return(xsVectorSet(42.34, -0.02, -17.34));
   if (k == 183) return(xsVectorSet(39.40, -0.02, -16.71));
   if (k == 184) return(xsVectorSet(36.46, 0.03, -16.16));
   if (k == 185) return(xsVectorSet(33.56, 0.16, -15.56));
   if (k == 186) return(xsVectorSet(30.85, 0.25, -14.57));
   if (k == 187) return(xsVectorSet(28.51, 0.23, -12.88));
   if (k == 188) return(xsVectorSet(26.70, 0.11, -10.54));
   if (k == 189) return(xsVectorSet(25.30, -0.05, -7.90));
   if (k == 190) return(xsVectorSet(23.89, -0.21, -5.33));
   if (k == 191) return(xsVectorSet(22.03, -0.23, -3.12));
   if (k == 192) return(xsVectorSet(19.58, -0.04, -1.46));
   if (k == 193) return(xsVectorSet(16.93, -0.07, -0.08));
   if (k == 194) return(xsVectorSet(14.28, -0.22, 1.14));
   if (k == 195) return(xsVectorSet(11.44, -0.21, 1.74));
   if (k == 196) return(xsVectorSet(8.50, -0.17, 1.60));
   if (k == 197) return(xsVectorSet(5.65, -0.14, 0.81));
   if (k == 198) return(xsVectorSet(2.95, -0.05, -0.47));
   if (k == 199) return(xsVectorSet(0.38, 0.10, -1.98));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(-2.26, 0.17, -3.27));
   if (k == 201) return(xsVectorSet(-5.13, 0.09, -4.06));
   if (k == 202) return(xsVectorSet(-8.06, -0.13, -4.45));
   if (k == 203) return(xsVectorSet(-10.36, -0.71, -4.86));
   if (k == 204) return(xsVectorSet(-11.92, -0.85, -5.95));
   if (k == 205) return(xsVectorSet(-12.07, -0.47, -8.39));
   if (k == 206) return(xsVectorSet(-10.44, -0.19, -10.77));
   if (k == 207) return(xsVectorSet(-8.11, -0.05, -12.62));
   if (k == 208) return(xsVectorSet(-5.59, 0.01, -14.25));
   if (k == 209) return(xsVectorSet(-3.07, 0.02, -15.88));
   if (k == 210) return(xsVectorSet(-0.59, 0.02, -17.56));
   if (k == 211) return(xsVectorSet(1.85, -0.01, -19.31));
   if (k == 212) return(xsVectorSet(4.30, -0.06, -21.03));
   if (k == 213) return(xsVectorSet(6.83, -0.13, -22.59));
   if (k == 214) return(xsVectorSet(9.52, -0.19, -23.78));
   if (k == 215) return(xsVectorSet(12.37, -0.22, -24.38));
   if (k == 216) return(xsVectorSet(15.28, -0.20, -24.25));
   if (k == 217) return(xsVectorSet(18.11, -0.15, -23.41));
   if (k == 218) return(xsVectorSet(20.75, -0.05, -22.02));
   if (k == 219) return(xsVectorSet(23.26, 0.09, -20.40));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(25.79, 0.22, -18.97));
   if (k == 221) return(xsVectorSet(28.56, 0.25, -18.17));
   if (k == 222) return(xsVectorSet(31.47, 0.21, -18.21));
   if (k == 223) return(xsVectorSet(34.30, 0.14, -19.03));
   if (k == 224) return(xsVectorSet(36.97, 0.04, -20.37));
   if (k == 225) return(xsVectorSet(39.53, -0.06, -21.93));
   if (k == 226) return(xsVectorSet(42.12, -0.17, -23.35));
   if (k == 227) return(xsVectorSet(44.87, -0.22, -24.28));
   if (k == 228) return(xsVectorSet(47.78, -0.20, -24.49));
   if (k == 229) return(xsVectorSet(50.70, -0.12, -23.98));
   if (k == 230) return(xsVectorSet(53.52, 0.01, -22.99));
   if (k == 231) return(xsVectorSet(56.23, 0.23, -21.93));
   if (k == 232) return(xsVectorSet(58.99, 0.32, -21.45));
   if (k == 233) return(xsVectorSet(61.84, 0.20, -22.01));
   if (k == 234) return(xsVectorSet(64.50, 0.06, -23.35));
   if (k == 235) return(xsVectorSet(67.00, -0.04, -24.99));
   if (k == 236) return(xsVectorSet(69.53, -0.09, -26.58));
   if (k == 237) return(xsVectorSet(72.19, -0.11, -27.92));
   if (k == 238) return(xsVectorSet(75.00, -0.10, -28.90));
   if (k == 239) return(xsVectorSet(77.92, -0.08, -29.52));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(80.90, -0.05, -29.83));
   if (k == 241) return(xsVectorSet(83.90, -0.02, -29.93));
   if (k == 242) return(xsVectorSet(86.90, 0, -29.94));
   if (k == 243) return(xsVectorSet(89.90, 0, -29.93));
   if (k == 244) return(xsVectorSet(92.90, 0, -29.93));
   if (k == 245) return(xsVectorSet(95.90, -0.01, -29.93));
   if (k == 246) return(xsVectorSet(98.89, 0.03, -29.89));
   if (k == 247) return(xsVectorSet(101.88, 0.07, -29.92));
   if (k == 248) return(xsVectorSet(104.87, 0.02, -30.19));
   if (k == 249) return(xsVectorSet(107.84, -0.02, -30.58));
   if (k == 250) return(xsVectorSet(110.82, -0.03, -30.93));
   if (k == 251) return(xsVectorSet(113.81, -0.03, -31.17));
   if (k == 252) return(xsVectorSet(116.80, -0.02, -31.30));
   if (k == 253) return(xsVectorSet(119.80, -0.01, -31.36));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_13(int k = 0)
{
   if (k == 262) return(xsVectorSet(122.48, -0.01, -28.60));
   if (k == 263) return(xsVectorSet(119.49, 0.02, -28.67));
   if (k == 264) return(xsVectorSet(116.49, 0.03, -28.71));
   if (k == 265) return(xsVectorSet(113.49, 0.01, -28.63));
   if (k == 266) return(xsVectorSet(110.49, -0.01, -28.49));
   if (k == 267) return(xsVectorSet(107.50, -0.02, -28.35));
   if (k == 268) return(xsVectorSet(104.50, -0.02, -28.26));
   if (k == 269) return(xsVectorSet(101.50, -0.01, -28.25));
   if (k == 270) return(xsVectorSet(98.50, 0.04, -28.29));
   if (k == 271) return(xsVectorSet(95.52, 0.09, -28.24));
   if (k == 272) return(xsVectorSet(92.55, 0.05, -27.92));
   if (k == 273) return(xsVectorSet(89.60, 0.01, -27.36));
   if (k == 274) return(xsVectorSet(86.66, -0.01, -26.76));
   if (k == 275) return(xsVectorSet(83.72, 0.02, -26.18));
   if (k == 276) return(xsVectorSet(80.79, 0.09, -25.57));
   if (k == 277) return(xsVectorSet(77.94, 0.07, -24.69));
   if (k == 278) return(xsVectorSet(75.16, 0.01, -23.56));
   if (k == 279) return(xsVectorSet(72.41, -0.04, -22.36));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(69.64, -0.07, -21.25));
   if (k == 281) return(xsVectorSet(66.79, -0.09, -20.35));
   if (k == 282) return(xsVectorSet(63.87, -0.08, -19.72));
   if (k == 283) return(xsVectorSet(60.89, -0.05, -19.40));
   if (k == 284) return(xsVectorSet(57.90, -0.01, -19.28));
   if (k == 285) return(xsVectorSet(54.90, 0.04, -19.23));
   if (k == 286) return(xsVectorSet(51.91, 0.06, -19.09));
   if (k == 287) return(xsVectorSet(48.94, 0.06, -18.73));
   if (k == 288) return(xsVectorSet(46.00, 0.03, -18.15));
   if (k == 289) return(xsVectorSet(43.09, -0.01, -17.43));
   if (k == 290) return(xsVectorSet(40.32, -0.05, -16.73));
   if (k == 291) return(xsVectorSet(38.13, -0.08, -16.27));
   if (k == 292) return(xsVectorSet(36.95, -0.09, -16.08));
   if (k == 293) return(xsVectorSet(36.61, -0.10, -16.04));
   if (k == 294) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 295) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 296) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 297) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 298) return(xsVectorSet(36.59, -0.10, -16.03));
   if (k == 299) return(xsVectorSet(36.59, -0.10, -16.03));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_3(int k = 0)
{
   if (k < 20) return(tail_3_0(k));
   if (k < 40) return(tail_3_1(k));
   if (k < 60) return(tail_3_2(k));
   if (k < 80) return(tail_3_3(k));
   if (k < 100) return(tail_3_4(k));
   if (k < 120) return(tail_3_5(k));
   if (k < 140) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 160) return(tail_3_7(k));
   if (k < 180) return(tail_3_8(k));
   if (k < 200) return(tail_3_9(k));
   if (k < 220) return(tail_3_10(k));
   if (k < 240) return(tail_3_11(k));
   if (k < 260) return(tail_3_12(k));
   if (k < 280) return(tail_3_13(k));
   if (k < 300) return(tail_3_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(-2.25, 0, -59.64));
   if (k == 1) return(xsVectorSet(-5.17, 0, -59.31));
   if (k == 2) return(xsVectorSet(-8.05, 0, -58.71));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_1(int k = 0)
{
   if (k == 38) return(xsVectorSet(-12.45, 0, -59.36));
   if (k == 39) return(xsVectorSet(-9.70, 0, -58.89));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(-6.77, 0, -59.33));
   if (k == 41) return(xsVectorSet(-3.90, 0, -60.00));
   if (k == 42) return(xsVectorSet(-1.20, 0, -60.08));
   if (k == 43) return(xsVectorSet(1.15, 0, -59.02));
   if (k == 44) return(xsVectorSet(2.82, 0, -56.85));
   if (k == 45) return(xsVectorSet(3.66, 0, -54.06));
   if (k == 46) return(xsVectorSet(3.99, 0, -51.09));
   if (k == 47) return(xsVectorSet(4.44, 0, -48.16));
   if (k == 48) return(xsVectorSet(5.34, 0, -45.32));
   if (k == 49) return(xsVectorSet(6.55, 0, -42.58));
   if (k == 50) return(xsVectorSet(7.76, 0, -39.84));
   if (k == 51) return(xsVectorSet(8.85, 0, -37.04));
   if (k == 52) return(xsVectorSet(9.84, 0, -34.21));
   if (k == 53) return(xsVectorSet(10.86, 0, -31.40));
   if (k == 54) return(xsVectorSet(12.07, 0, -28.68));
   if (k == 55) return(xsVectorSet(13.63, 0, -26.21));
   if (k == 56) return(xsVectorSet(15.71, 0, -24.14));
   if (k == 57) return(xsVectorSet(18.16, 0, -22.46));
   if (k == 58) return(xsVectorSet(20.79, 0, -21.02));
   if (k == 59) return(xsVectorSet(23.49, 0, -19.74));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(26.27, 0, -18.71));
   if (k == 61) return(xsVectorSet(29.13, 0, -18.19));
   if (k == 62) return(xsVectorSet(32.01, 0, -18.39));
   if (k == 63) return(xsVectorSet(34.80, 0, -19.32));
   if (k == 64) return(xsVectorSet(37.44, 0, -20.72));
   if (k == 65) return(xsVectorSet(39.96, 0, -22.23));
   if (k == 66) return(xsVectorSet(42.14, 0, -23.37));
   if (k == 67) return(xsVectorSet(43.53, 0, -23.91));
   if (k == 68) return(xsVectorSet(44.04, 0, -24.06));
   if (k == 69) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 70) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 71) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 72) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 73) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 74) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 75) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 76) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 77) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 78) return(xsVectorSet(44.11, 0, -24.08));
   if (k == 79) return(xsVectorSet(44.16, 0, -24.09));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(44.64, 0, -24.21));
   if (k == 81) return(xsVectorSet(46.04, 0, -24.42));
   if (k == 82) return(xsVectorSet(48.41, 0, -24.37));
   if (k == 83) return(xsVectorSet(51.23, 0, -23.75));
   if (k == 84) return(xsVectorSet(54.04, 0, -22.71));
   if (k == 85) return(xsVectorSet(56.78, 0, -21.72));
   if (k == 86) return(xsVectorSet(59.55, 0, -21.51));
   if (k == 87) return(xsVectorSet(62.33, 0, -22.30));
   if (k == 88) return(xsVectorSet(64.94, 0, -23.73));
   if (k == 89) return(xsVectorSet(67.46, 0, -25.36));
   if (k == 90) return(xsVectorSet(70.03, 0, -26.88));
   if (k == 91) return(xsVectorSet(72.73, 0, -28.12));
   if (k == 92) return(xsVectorSet(75.57, 0, -29.02));
   if (k == 93) return(xsVectorSet(78.50, 0, -29.56));
   if (k == 94) return(xsVectorSet(81.48, 0, -29.83));
   if (k == 95) return(xsVectorSet(84.48, 0, -29.91));
   if (k == 96) return(xsVectorSet(87.48, 0, -29.92));
   if (k == 97) return(xsVectorSet(90.48, 0, -29.93));
   if (k == 98) return(xsVectorSet(93.48, 0, -29.93));
   if (k == 99) return(xsVectorSet(96.48, 0, -29.92));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_5(int k = 0)
{
   if (k == 100) return(xsVectorSet(99.48, 0, -29.87));
   if (k == 101) return(xsVectorSet(102.46, 0, -29.96));
   if (k == 102) return(xsVectorSet(105.44, 0, -30.29));
   if (k == 103) return(xsVectorSet(108.42, 0, -30.67));
   if (k == 104) return(xsVectorSet(111.40, 0, -30.99));
   if (k == 105) return(xsVectorSet(114.39, 0, -31.19));
   if (k == 106) return(xsVectorSet(117.39, 0, -31.30));
   if (k == 107) return(xsVectorSet(120.39, 0, -31.35));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_12(int k = 0)
{
   if (k == 249) return(xsVectorSet(121.06, 0, -28.64));
   if (k == 250) return(xsVectorSet(118.06, 0, -28.71));
   if (k == 251) return(xsVectorSet(115.06, 0, -28.68));
   if (k == 252) return(xsVectorSet(112.07, 0, -28.56));
   if (k == 253) return(xsVectorSet(109.07, 0, -28.41));
   if (k == 254) return(xsVectorSet(106.07, 0, -28.29));
   if (k == 255) return(xsVectorSet(103.07, 0, -28.25));
   if (k == 256) return(xsVectorSet(100.08, 0, -28.27));
   if (k == 257) return(xsVectorSet(97.08, 0, -28.30));
   if (k == 258) return(xsVectorSet(94.10, 0, -28.11));
   if (k == 259) return(xsVectorSet(91.15, 0, -27.65));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_13(int k = 0)
{
   if (k == 260) return(xsVectorSet(88.21, 0, -27.05));
   if (k == 261) return(xsVectorSet(85.26, 0, -26.47));
   if (k == 262) return(xsVectorSet(82.32, 0, -25.91));
   if (k == 263) return(xsVectorSet(79.43, 0, -25.19));
   if (k == 264) return(xsVectorSet(76.62, 0, -24.15));
   if (k == 265) return(xsVectorSet(73.86, 0, -22.97));
   if (k == 266) return(xsVectorSet(71.10, 0, -21.81));
   if (k == 267) return(xsVectorSet(68.29, 0, -20.79));
   if (k == 268) return(xsVectorSet(65.41, 0, -20.03));
   if (k == 269) return(xsVectorSet(62.46, 0, -19.56));
   if (k == 270) return(xsVectorSet(59.47, 0, -19.35));
   if (k == 271) return(xsVectorSet(56.47, 0, -19.28));
   if (k == 272) return(xsVectorSet(53.48, 0, -19.19));
   if (k == 273) return(xsVectorSet(50.49, 0, -18.94));
   if (k == 274) return(xsVectorSet(47.54, 0, -18.47));
   if (k == 275) return(xsVectorSet(44.62, 0, -17.80));
   if (k == 276) return(xsVectorSet(41.71, 0, -17.06));
   if (k == 277) return(xsVectorSet(38.79, 0, -16.39));
   if (k == 278) return(xsVectorSet(35.85, 0, -15.96));
   if (k == 279) return(xsVectorSet(32.88, 0, -15.88));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(29.93, 0, -16.22));
   if (k == 281) return(xsVectorSet(27.07, 0, -17.00));
   if (k == 282) return(xsVectorSet(24.31, 0, -18.14));
   if (k == 283) return(xsVectorSet(21.66, 0, -19.53));
   if (k == 284) return(xsVectorSet(19.10, 0, -21.08));
   if (k == 285) return(xsVectorSet(16.63, 0, -22.77));
   if (k == 286) return(xsVectorSet(14.29, 0, -24.63));
   if (k == 287) return(xsVectorSet(12.16, 0, -26.71));
   if (k == 288) return(xsVectorSet(10.30, 0, -29.03));
   if (k == 289) return(xsVectorSet(8.73, 0, -31.56));
   if (k == 290) return(xsVectorSet(7.39, 0, -34.24));
   if (k == 291) return(xsVectorSet(6.21, 0, -37.00));
   if (k == 292) return(xsVectorSet(5.16, 0, -39.80));
   if (k == 293) return(xsVectorSet(4.25, 0, -42.65));
   if (k == 294) return(xsVectorSet(3.56, 0, -45.56));
   if (k == 295) return(xsVectorSet(3.14, 0, -48.52));
   if (k == 296) return(xsVectorSet(2.89, 0, -51.51));
   if (k == 297) return(xsVectorSet(2.59, 0, -54.47));
   if (k == 298) return(xsVectorSet(1.92, 0, -57.08));
   if (k == 299) return(xsVectorSet(0.33, 0, -58.92));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_4(int k = 0)
{
   if (k < 20) return(tail_4_0(k));
   if (k < 40) return(tail_4_1(k));
   if (k < 60) return(tail_4_2(k));
   if (k < 80) return(tail_4_3(k));
   if (k < 100) return(tail_4_4(k));
   if (k < 120) return(tail_4_5(k));
   if (k < 140) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 160) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 180) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 200) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 220) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 240) return(xsVectorSet(0.0, -1.0, 0.0));
   if (k < 260) return(tail_4_12(k));
   if (k < 280) return(tail_4_13(k));
   if (k < 300) return(tail_4_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_0(int k = 0)
{
   if (k == 0) return(xsVectorSet(67.56, -0.52, -22.79));
   if (k == 1) return(xsVectorSet(64.82, -0.73, -21.53));
   if (k == 2) return(xsVectorSet(61.94, -0.69, -20.52));
   if (k == 3) return(xsVectorSet(58.93, -0.18, -20.06));
   if (k == 4) return(xsVectorSet(55.94, 0.34, -20.37));
   if (k == 5) return(xsVectorSet(53.01, 0.73, -21.05));
   if (k == 6) return(xsVectorSet(50.03, 0.80, -21.66));
   if (k == 7) return(xsVectorSet(46.97, 0.41, -21.77));
   if (k == 8) return(xsVectorSet(44.03, 0.04, -21.08));
   if (k == 9) return(xsVectorSet(41.25, -0.16, -19.95));
   if (k == 10) return(xsVectorSet(38.52, -0.13, -18.72));
   if (k == 11) return(xsVectorSet(35.73, 0.44, -17.59));
   if (k == 12) return(xsVectorSet(32.81, 0.96, -16.84));
   if (k == 13) return(xsVectorSet(29.85, 1.02, -15.97));
   if (k == 14) return(xsVectorSet(27.16, 0.89, -14.44));
   if (k == 15) return(xsVectorSet(25.00, 0.13, -12.25));
   if (k == 16) return(xsVectorSet(23.75, -0.84, -9.52));
   if (k == 17) return(xsVectorSet(23.02, -0.99, -6.54));
   if (k == 18) return(xsVectorSet(21.70, -0.99, -3.75));
   if (k == 19) return(xsVectorSet(19.72, -0.99, -1.37));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_1(int k = 0)
{
   if (k == 20) return(xsVectorSet(17.23, -0.99, 0.45));
   if (k == 21) return(xsVectorSet(14.36, -0.99, 1.60));
   if (k == 22) return(xsVectorSet(11.30, -0.73, 2.00));
   if (k == 23) return(xsVectorSet(8.28, -0.02, 1.54));
   if (k == 24) return(xsVectorSet(5.58, 0.30, 0.24));
   if (k == 25) return(xsVectorSet(2.93, 1.50, -1.18));
   if (k == 26) return(xsVectorSet(0.32, 1.34, -3.12));
   if (k == 27) return(xsVectorSet(-2.76, 0.15, -3.71));
   if (k == 28) return(xsVectorSet(-5.20, 0, -2.85));
   if (k == 29) return(xsVectorSet(-6.78, -0.01, -2.18));
   if (k == 30) return(xsVectorSet(-7.40, -0.03, -1.92));
   if (k == 31) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 32) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 33) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 34) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 35) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 36) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 37) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 38) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 39) return(xsVectorSet(-7.50, -0.03, -1.87));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_2(int k = 0)
{
   if (k == 40) return(xsVectorSet(-7.53, -0.04, -1.86));
   if (k == 41) return(xsVectorSet(-7.91, -0.07, -1.70));
   if (k == 42) return(xsVectorSet(-9.10, -0.35, -1.20));
   if (k == 43) return(xsVectorSet(-11.22, -1.71, -0.26));
   if (k == 44) return(xsVectorSet(-13.75, -2.62, 1.64));
   if (k == 45) return(xsVectorSet(-17.54, -2.65, 2.91));
   if (k == 46) return(xsVectorSet(-20.89, -2.21, 0.68));
   if (k == 47) return(xsVectorSet(-20.86, -0.44, -2.93));
   if (k == 48) return(xsVectorSet(-18.35, 0, -4.59));
   if (k == 49) return(xsVectorSet(-15.63, 0, -5.85));
   if (k == 50) return(xsVectorSet(-12.91, -0.06, -7.11));
   if (k == 51) return(xsVectorSet(-10.20, 0.46, -8.41));
   if (k == 52) return(xsVectorSet(-7.35, 0.99, -9.41));
   if (k == 53) return(xsVectorSet(-4.48, 0.70, -10.55));
   if (k == 54) return(xsVectorSet(-2.10, -0.18, -12.45));
   if (k == 55) return(xsVectorSet(-0.43, -0.95, -14.94));
   if (k == 56) return(xsVectorSet(1.07, -0.99, -17.64));
   if (k == 57) return(xsVectorSet(3.15, -0.99, -19.92));
   if (k == 58) return(xsVectorSet(5.74, -0.99, -21.61));
   if (k == 59) return(xsVectorSet(8.66, -0.99, -22.61));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_3(int k = 0)
{
   if (k == 60) return(xsVectorSet(11.74, -0.93, -22.86));
   if (k == 61) return(xsVectorSet(14.77, -0.38, -22.33));
   if (k == 62) return(xsVectorSet(17.42, 0.67, -20.89));
   if (k == 63) return(xsVectorSet(19.62, 1.01, -18.79));
   if (k == 64) return(xsVectorSet(22.11, 1.01, -16.95));
   if (k == 65) return(xsVectorSet(24.98, 0.81, -15.80));
   if (k == 66) return(xsVectorSet(28.03, 0.42, -15.51));
   if (k == 67) return(xsVectorSet(31.00, 0.23, -16.01));
   if (k == 68) return(xsVectorSet(33.87, 0.05, -16.89));
   if (k == 69) return(xsVectorSet(36.66, -0.22, -18.01));
   if (k == 70) return(xsVectorSet(39.39, -0.69, -19.26));
   if (k == 71) return(xsVectorSet(42.12, -0.80, -20.61));
   if (k == 72) return(xsVectorSet(45.04, -0.54, -21.50));
   if (k == 73) return(xsVectorSet(48.06, -0.03, -21.68));
   if (k == 74) return(xsVectorSet(51.03, 0.50, -21.22));
   if (k == 75) return(xsVectorSet(53.96, 0.78, -20.50));
   if (k == 76) return(xsVectorSet(56.98, 0.62, -20.02));
   if (k == 77) return(xsVectorSet(60.01, 0.36, -20.21));
   if (k == 78) return(xsVectorSet(62.92, 0.12, -20.96));
   if (k == 79) return(xsVectorSet(65.71, -0.09, -22.07));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_4(int k = 0)
{
   if (k == 80) return(xsVectorSet(68.43, -0.26, -23.35));
   if (k == 81) return(xsVectorSet(71.14, -0.35, -24.63));
   if (k == 82) return(xsVectorSet(73.92, -0.32, -25.79));
   if (k == 83) return(xsVectorSet(76.80, -0.24, -26.68));
   if (k == 84) return(xsVectorSet(79.73, -0.10, -27.31));
   if (k == 85) return(xsVectorSet(82.71, 0.05, -27.71));
   if (k == 86) return(xsVectorSet(85.70, -0.09, -27.96));
   if (k == 87) return(xsVectorSet(88.68, -0.16, -28.32));
   if (k == 88) return(xsVectorSet(91.66, 0, -28.64));
   if (k == 89) return(xsVectorSet(94.66, -0.03, -28.77));
   if (k == 90) return(xsVectorSet(97.66, -0.03, -28.92));
   if (k == 91) return(xsVectorSet(100.65, -0.01, -29.04));
   if (k == 92) return(xsVectorSet(103.65, 0, -29.13));
   if (k == 93) return(xsVectorSet(106.65, -0.03, -29.21));
   if (k == 94) return(xsVectorSet(109.65, -0.04, -29.30));
   if (k == 95) return(xsVectorSet(112.65, -0.02, -29.39));
   if (k == 96) return(xsVectorSet(115.65, -0.01, -29.43));
   if (k == 97) return(xsVectorSet(118.65, -0.01, -29.45));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_5(int k = 0)
{
   if (k == 117) return(xsVectorSet(126.64, 0.01, -29.48));
   if (k == 118) return(xsVectorSet(123.64, 0.02, -29.47));
   if (k == 119) return(xsVectorSet(120.64, 0.03, -29.46));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_6(int k = 0)
{
   if (k == 120) return(xsVectorSet(117.64, 0.04, -29.45));
   if (k == 121) return(xsVectorSet(114.64, 0.01, -29.42));
   if (k == 122) return(xsVectorSet(111.64, 0, -29.35));
   if (k == 123) return(xsVectorSet(108.64, 0.02, -29.27));
   if (k == 124) return(xsVectorSet(105.64, 0.04, -29.19));
   if (k == 125) return(xsVectorSet(102.64, 0, -29.11));
   if (k == 126) return(xsVectorSet(99.65, 0.09, -28.98));
   if (k == 127) return(xsVectorSet(96.65, 0.16, -28.90));
   if (k == 128) return(xsVectorSet(93.65, -0.02, -28.79));
   if (k == 129) return(xsVectorSet(90.66, 0.02, -28.46));
   if (k == 130) return(xsVectorSet(87.68, 0.19, -28.18));
   if (k == 131) return(xsVectorSet(84.95, 0.29, -27.99));
   if (k == 132) return(xsVectorSet(82.96, 0.33, -27.81));
   if (k == 133) return(xsVectorSet(82.05, 0.34, -27.70));
   if (k == 134) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 135) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 136) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 137) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 138) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 139) return(xsVectorSet(81.84, 0.35, -27.68));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_7(int k = 0)
{
   if (k == 140) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 141) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 142) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 143) return(xsVectorSet(81.83, 0.35, -27.68));
   if (k == 144) return(xsVectorSet(81.57, 0.35, -27.64));
   if (k == 145) return(xsVectorSet(80.57, 0.35, -27.50));
   if (k == 146) return(xsVectorSet(78.51, 0.31, -27.12));
   if (k == 147) return(xsVectorSet(75.81, 0.16, -26.40));
   if (k == 148) return(xsVectorSet(73.00, -0.03, -25.35));
   if (k == 149) return(xsVectorSet(70.27, -0.26, -24.11));
   if (k == 150) return(xsVectorSet(67.56, -0.52, -22.79));
   if (k == 151) return(xsVectorSet(64.82, -0.73, -21.53));
   if (k == 152) return(xsVectorSet(61.94, -0.69, -20.52));
   if (k == 153) return(xsVectorSet(58.93, -0.18, -20.06));
   if (k == 154) return(xsVectorSet(55.94, 0.34, -20.37));
   if (k == 155) return(xsVectorSet(53.01, 0.73, -21.05));
   if (k == 156) return(xsVectorSet(50.03, 0.80, -21.66));
   if (k == 157) return(xsVectorSet(46.97, 0.41, -21.77));
   if (k == 158) return(xsVectorSet(44.03, 0.04, -21.08));
   if (k == 159) return(xsVectorSet(41.25, -0.16, -19.95));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_8(int k = 0)
{
   if (k == 160) return(xsVectorSet(38.52, -0.13, -18.72));
   if (k == 161) return(xsVectorSet(35.73, 0.44, -17.59));
   if (k == 162) return(xsVectorSet(32.81, 0.96, -16.84));
   if (k == 163) return(xsVectorSet(29.85, 1.02, -15.97));
   if (k == 164) return(xsVectorSet(27.16, 0.89, -14.44));
   if (k == 165) return(xsVectorSet(25.00, 0.13, -12.25));
   if (k == 166) return(xsVectorSet(23.75, -0.84, -9.52));
   if (k == 167) return(xsVectorSet(23.02, -0.99, -6.54));
   if (k == 168) return(xsVectorSet(21.70, -0.99, -3.75));
   if (k == 169) return(xsVectorSet(19.72, -0.99, -1.37));
   if (k == 170) return(xsVectorSet(17.23, -0.99, 0.45));
   if (k == 171) return(xsVectorSet(14.36, -0.99, 1.60));
   if (k == 172) return(xsVectorSet(11.30, -0.73, 2.00));
   if (k == 173) return(xsVectorSet(8.28, -0.02, 1.54));
   if (k == 174) return(xsVectorSet(5.58, 0.30, 0.24));
   if (k == 175) return(xsVectorSet(2.93, 1.50, -1.18));
   if (k == 176) return(xsVectorSet(0.32, 1.34, -3.12));
   if (k == 177) return(xsVectorSet(-2.76, 0.15, -3.71));
   if (k == 178) return(xsVectorSet(-5.20, 0, -2.85));
   if (k == 179) return(xsVectorSet(-6.78, -0.01, -2.18));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_9(int k = 0)
{
   if (k == 180) return(xsVectorSet(-7.40, -0.03, -1.92));
   if (k == 181) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 182) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 183) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 184) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 185) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 186) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 187) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 188) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 189) return(xsVectorSet(-7.50, -0.03, -1.87));
   if (k == 190) return(xsVectorSet(-7.53, -0.04, -1.86));
   if (k == 191) return(xsVectorSet(-7.91, -0.07, -1.70));
   if (k == 192) return(xsVectorSet(-9.10, -0.35, -1.20));
   if (k == 193) return(xsVectorSet(-11.22, -1.71, -0.26));
   if (k == 194) return(xsVectorSet(-13.75, -2.62, 1.64));
   if (k == 195) return(xsVectorSet(-17.54, -2.65, 2.91));
   if (k == 196) return(xsVectorSet(-20.89, -2.21, 0.68));
   if (k == 197) return(xsVectorSet(-20.86, -0.44, -2.93));
   if (k == 198) return(xsVectorSet(-18.35, 0, -4.59));
   if (k == 199) return(xsVectorSet(-15.63, 0, -5.85));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_10(int k = 0)
{
   if (k == 200) return(xsVectorSet(-12.91, -0.06, -7.11));
   if (k == 201) return(xsVectorSet(-10.20, 0.46, -8.41));
   if (k == 202) return(xsVectorSet(-7.35, 0.99, -9.41));
   if (k == 203) return(xsVectorSet(-4.48, 0.70, -10.55));
   if (k == 204) return(xsVectorSet(-2.10, -0.18, -12.45));
   if (k == 205) return(xsVectorSet(-0.43, -0.95, -14.94));
   if (k == 206) return(xsVectorSet(1.07, -0.99, -17.64));
   if (k == 207) return(xsVectorSet(3.15, -0.99, -19.92));
   if (k == 208) return(xsVectorSet(5.74, -0.99, -21.61));
   if (k == 209) return(xsVectorSet(8.66, -0.99, -22.61));
   if (k == 210) return(xsVectorSet(11.74, -0.93, -22.86));
   if (k == 211) return(xsVectorSet(14.77, -0.38, -22.33));
   if (k == 212) return(xsVectorSet(17.42, 0.67, -20.89));
   if (k == 213) return(xsVectorSet(19.62, 1.01, -18.79));
   if (k == 214) return(xsVectorSet(22.11, 1.01, -16.95));
   if (k == 215) return(xsVectorSet(24.98, 0.81, -15.80));
   if (k == 216) return(xsVectorSet(28.03, 0.42, -15.51));
   if (k == 217) return(xsVectorSet(31.00, 0.23, -16.01));
   if (k == 218) return(xsVectorSet(33.87, 0.05, -16.89));
   if (k == 219) return(xsVectorSet(36.66, -0.22, -18.01));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_11(int k = 0)
{
   if (k == 220) return(xsVectorSet(39.39, -0.69, -19.26));
   if (k == 221) return(xsVectorSet(42.12, -0.80, -20.61));
   if (k == 222) return(xsVectorSet(45.04, -0.54, -21.50));
   if (k == 223) return(xsVectorSet(48.06, -0.03, -21.68));
   if (k == 224) return(xsVectorSet(51.03, 0.50, -21.22));
   if (k == 225) return(xsVectorSet(53.96, 0.78, -20.50));
   if (k == 226) return(xsVectorSet(56.98, 0.62, -20.02));
   if (k == 227) return(xsVectorSet(60.01, 0.36, -20.21));
   if (k == 228) return(xsVectorSet(62.92, 0.12, -20.96));
   if (k == 229) return(xsVectorSet(65.71, -0.09, -22.07));
   if (k == 230) return(xsVectorSet(68.43, -0.26, -23.35));
   if (k == 231) return(xsVectorSet(71.14, -0.35, -24.63));
   if (k == 232) return(xsVectorSet(73.92, -0.32, -25.79));
   if (k == 233) return(xsVectorSet(76.80, -0.24, -26.68));
   if (k == 234) return(xsVectorSet(79.73, -0.10, -27.31));
   if (k == 235) return(xsVectorSet(82.71, 0.05, -27.71));
   if (k == 236) return(xsVectorSet(85.70, -0.09, -27.96));
   if (k == 237) return(xsVectorSet(88.68, -0.16, -28.32));
   if (k == 238) return(xsVectorSet(91.66, 0, -28.64));
   if (k == 239) return(xsVectorSet(94.66, -0.03, -28.77));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_12(int k = 0)
{
   if (k == 240) return(xsVectorSet(97.66, -0.03, -28.92));
   if (k == 241) return(xsVectorSet(100.65, -0.01, -29.04));
   if (k == 242) return(xsVectorSet(103.65, 0, -29.13));
   if (k == 243) return(xsVectorSet(106.65, -0.03, -29.21));
   if (k == 244) return(xsVectorSet(109.65, -0.04, -29.30));
   if (k == 245) return(xsVectorSet(112.65, -0.02, -29.39));
   if (k == 246) return(xsVectorSet(115.65, -0.01, -29.43));
   if (k == 247) return(xsVectorSet(118.65, -0.01, -29.45));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_13(int k = 0)
{
   if (k == 267) return(xsVectorSet(126.64, 0.01, -29.48));
   if (k == 268) return(xsVectorSet(123.64, 0.02, -29.47));
   if (k == 269) return(xsVectorSet(120.64, 0.03, -29.46));
   if (k == 270) return(xsVectorSet(117.64, 0.04, -29.45));
   if (k == 271) return(xsVectorSet(114.64, 0.01, -29.42));
   if (k == 272) return(xsVectorSet(111.64, 0, -29.35));
   if (k == 273) return(xsVectorSet(108.64, 0.02, -29.27));
   if (k == 274) return(xsVectorSet(105.64, 0.04, -29.19));
   if (k == 275) return(xsVectorSet(102.64, 0, -29.11));
   if (k == 276) return(xsVectorSet(99.65, 0.09, -28.98));
   if (k == 277) return(xsVectorSet(96.65, 0.16, -28.90));
   if (k == 278) return(xsVectorSet(93.65, -0.02, -28.79));
   if (k == 279) return(xsVectorSet(90.66, 0.02, -28.46));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5_14(int k = 0)
{
   if (k == 280) return(xsVectorSet(87.68, 0.19, -28.18));
   if (k == 281) return(xsVectorSet(84.95, 0.29, -27.99));
   if (k == 282) return(xsVectorSet(82.96, 0.33, -27.81));
   if (k == 283) return(xsVectorSet(82.05, 0.34, -27.70));
   if (k == 284) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 285) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 286) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 287) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 288) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 289) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 290) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 291) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 292) return(xsVectorSet(81.84, 0.35, -27.68));
   if (k == 293) return(xsVectorSet(81.83, 0.35, -27.68));
   if (k == 294) return(xsVectorSet(81.57, 0.35, -27.64));
   if (k == 295) return(xsVectorSet(80.57, 0.35, -27.50));
   if (k == 296) return(xsVectorSet(78.51, 0.31, -27.12));
   if (k == 297) return(xsVectorSet(75.81, 0.16, -26.40));
   if (k == 298) return(xsVectorSet(73.00, -0.03, -25.35));
   if (k == 299) return(xsVectorSet(70.27, -0.26, -24.11));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail_5(int k = 0)
{
   if (k < 20) return(tail_5_0(k));
   if (k < 40) return(tail_5_1(k));
   if (k < 60) return(tail_5_2(k));
   if (k < 80) return(tail_5_3(k));
   if (k < 100) return(tail_5_4(k));
   if (k < 120) return(tail_5_5(k));
   if (k < 140) return(tail_5_6(k));
   if (k < 160) return(tail_5_7(k));
   if (k < 180) return(tail_5_8(k));
   if (k < 200) return(tail_5_9(k));
   if (k < 220) return(tail_5_10(k));
   if (k < 240) return(tail_5_11(k));
   if (k < 260) return(tail_5_12(k));
   if (k < 280) return(tail_5_13(k));
   if (k < 300) return(tail_5_14(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}
vector tail(int v = 0, int k = 0)
{
   if (v == 0) return(tail_0(k));
   if (v == 1) return(tail_1(k));
   if (v == 2) return(tail_2(k));
   if (v == 3) return(tail_3(k));
   if (v == 4) return(tail_4(k));
   if (v == 5) return(tail_5(k));
   return(xsVectorSet(0.0, -1.0, 0.0));
}

void play(int v = 0, int k = 0)              // every unit of a vehicle starts a clip, and its keeper starts to wait
{
   int u = 0;
   for (u = 0; < 7)
   {
      if (vehicleOf(u) == v) hcUnitPlayAnim(getUnit(u), what(k), 600.0, 1, false);
   }
   setStep(v, k);
   setBusy(v, 0);
   gNow = begins(k);
   if (lasts(k) > 0.0) hcUnitWait(getKeeper(v), lasts(k), false);
}
rule streets active highFrequency
{
   if (getRound(5) < 0) return;
   int v = 0;
   int now = 0;
   for (v = 0; < 6)
   {
      now = hcUnitGetActionType(getRound(v));
      if (now == cWaits) setTurning(v, 1);
      if (now != cWaits)
      {
         if (getTurning(v) == 1)
         {
            setTurning(v, 0);
            hcUnitWait(getRound(v), 300.0, false);
            play(v, loopOf(v));
         }
      }
      now = hcUnitGetActionType(getKeeper(v));
      if (now == cWaits) setBusy(v, 1);
      if (now != cWaits)
      {
         if (getBusy(v) == 1) play(v, getStep(v) + 1);
      }
   }
}
float gNear = 0.0;                            // what near() found: how far, the nearest point, and the way the vehicle goes there
vector gPoint = cInvalidVector;
vector gWay = cInvalidVector;
void near(vector at = cInvalidVector, vector a = cInvalidVector, vector b = cInvalidVector)
{
   vector d = b - a;
   vector e = at - a;
   float dx = xsVectorGetX(d);
   float dz = xsVectorGetZ(d);
   float l = dx * dx + dz * dz;
   if (l < 0.0001) return;
   float f = (xsVectorGetX(e) * dx + xsVectorGetZ(e) * dz) / l;
   if (f < 0.0) f = 0.0;
   if (f > 1.0) f = 1.0;
   float px = xsVectorGetX(a) + dx * f;
   float pz = xsVectorGetZ(a) + dz * f;
   vector p = xsVectorSet(px, 0.0, pz);
   float r = xsVectorLength(xsVectorSet(xsVectorGetX(at) - px, 0.0, xsVectorGetZ(at) - pz));
   if (r < gNear)
   {
      gNear = r;
      gPoint = p;
      gWay = xsVectorNormalize(xsVectorSet(dx, 0.0, dz));
   }
}
void look(int v = 0, float now = 0.0)        // who stands in the way of a vehicle, now and in the next four seconds, steps aside
{
   float t = now;
   while (t >= 300.0) t = t - 300.0;
   int k = t;
   float part = t - k;
   vector n0 = nose(v, k);
   int room = xsVectorGetY(n0);
   if (room < 0) return;
   int k1 = k + 1;
   if (k1 >= 300) k1 = 0;
   int k2 = k + 3;
   if (k2 >= 300) k2 = k2 - 300;
   int k3 = k + 5;
   if (k3 >= 300) k3 = k3 - 300;
   vector n1 = nose(v, k1);
   if (xsVectorGetY(n1) < 0.0) return;
   vector n2 = nose(v, k2);
   if (xsVectorGetY(n2) < 0.0) n2 = n1;
   vector n3 = nose(v, k3);
   if (xsVectorGetY(n3) < 0.0) n3 = n2;
   vector here = n0 + (n1 - n0) * part;
   vector t0 = tail(v, k);
   vector back = t0 + (tail(v, k1) - t0) * part;
   float bend = xsVectorGetY(back);
   float along = longOf(v) - bend * bend / (2.0 * longOf(v));
   vector ahead = xsVectorNormalize(xsVectorSet(xsVectorGetX(here) - xsVectorGetX(back), 0.0, xsVectorGetZ(here) - xsVectorGetZ(back)));
   vector joint = xsVectorSet(xsVectorGetX(back) + xsVectorGetX(ahead) * along - xsVectorGetZ(ahead) * bend, 0.0, xsVectorGetZ(back) + xsVectorGetZ(ahead) * along + xsVectorGetX(ahead) * bend);
   float clear = roomOf(v);
   float wide = 0.0;
   int w = 0;
   int i = 0;
   int many = 0;
   int who = -1;
   bool free = true;
   bool again = false;
   bool beside = false;
   bool keep = false;
   float side = 1.0;
   float cross = 0.0;
   vector at = cInvalidVector;
   vector to = cInvalidVector;
   for (w = 0; < 5)
   {
      many = hcGetNumberUnitsWithAI(walkers(w));
      for (i = 0; < many)
      {
         who = hcGetUnitWithAI(walkers(w), i);
         free = gAge >= getAside(who);
         again = (getPusher(who) >= 0) && (getPusher(who) != v);
         if (free || (getPusher(who) >= 0))
         {
            at = hcUnitGetPosition(who);
            gNear = 1000.0;
            near(at, back, joint);
            near(at, joint, here);
            if ((gNear < clear) && (gAge >= getAside(who) - 1.0)) again = true;    // it is upon them all the same: once more
            if ((gNear < 14.0) && (free || again))
            {
               beside = gNear < clear + 0.31;
               near(at, here, n1);
               wide = clear;
               if (gNear < clear + 0.31) wide = clear + 0.31;   // beside it, or before it in a second: they wait until it has gone by
               if (free)                   // who has just made way for another vehicle does it for this one only when it is upon them
               {
                  near(at, n1, n2);
                  near(at, n2, n3);
               }
               if (gNear < wide)
               {
                  cross = xsVectorGetX(gWay) * (xsVectorGetZ(at) - xsVectorGetZ(gPoint)) - xsVectorGetZ(gWay) * (xsVectorGetX(at) - xsVectorGetX(gPoint));
                  side = 1.0;
                  if (cross < 0.0) side = -1.0;
                  keep = beside && (((room == 1) && (side < 0.0)) || ((room == 2) && (side > 0.0)));   // the other side has the room, but the way there is under the vehicle
                  if (keep == false)
                  {
                     if (room == 1) side = 1.0;
                     if (room == 2) side = -1.0;
                  }
                  to = xsVectorSet(xsVectorGetX(gPoint) - xsVectorGetZ(gWay) * side * (clear + 0.49), xsVectorGetY(at), xsVectorGetZ(gPoint) + xsVectorGetX(gWay) * side * (clear + 0.49));
                  setAside(who, gAge + 1.5);
                  setPusher(who, v);
                  if (hcUnitMoveToPos(who, -1, to, 2.4, 0.1, false) == false)
                  {
                     if (keep)
                     {
                        to = at;              // no room: they stop where they are
                     }
                     else
                     {
                        side = 0.0 - side;    // no way there: the other side
                        to = xsVectorSet(xsVectorGetX(gPoint) - xsVectorGetZ(gWay) * side * (clear + 0.49), xsVectorGetY(at), xsVectorGetZ(gPoint) + xsVectorGetX(gWay) * side * (clear + 0.49));
                     }
                     hcUnitMoveToPos(who, -1, to, 2.4, 0.1, false);
                  }
                  hcUnitTurn(who, xsVectorSet(xsVectorGetZ(gWay) * side, 0.0, 0.0 - xsVectorGetX(gWay) * side), 240.0, true);
                  hcUnitWait(who, 1.5, true);
                  if (w == 4)              // a shipment's: then on to the ship (512: cWaypointMaskShipmentEnd, a name only a unit's script has)
                  {
                     hcUnitMoveToWPID(who, -1, hcGetRandomWPID(512), 0.0, 0.2, true);
                     hcUnitExit(who, true);
                  }
               }
            }
         }
      }
   }
}
rule people active highFrequency
{
   if (gTicker < 0) return;
   if (hcUnitGetActionType(gTicker) == cWaits)
   {
      gTicking = true;
   }
   else
   {
      if (gTicking)
      {
         gTicking = false;
         gNow = gNow + 0.25;
         gAge = gAge + 0.25;
         if (gNow >= 300.0) gNow = gNow - 300.0;
         hcUnitWait(gTicker, 0.25, false);
         gLook = -1;
      }
   }
   if (gLook >= 5) return;                 // four times a second, a vehicle a frame
   gLook = gLook + 1;
   if ((gLook == 4) && (gCab == false)) return;
   look(gLook, gNow);
}
rule unlocks active minInterval 1 maxInterval 1
{
   if (gTicker < 0) return;
   bool on = hcGetNumberUnitsWithAI("western_electric") > 0;
   if (on != gModern)
   {
      gModern = on;
      hcUnitSetVisible(getUnit(6), on);
      hcUnitSetVisible(getUnit(5), on == false);
      hcUnitSetVisible(gWires, on);
   }
   on = hcGetNumberUnitsWithAI("western_hansom") > 0;
   if (on != gCab)
   {
      gCab = on;
      hcUnitSetVisible(getUnit(4), on);
   }
}
void gameOver(int gameOverState = -1)        // as in the game's own script of a city
{
}
void main(void)
{
   hcSetXSHandler("gameOver", cXSHCGameOverHandler);
   hcPopulateHomeCity();
   setUnit(0, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_brougham_red.xml", "western_vehicle", xsVectorSet(0.0, 0.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), true));
   setUnit(1, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_brougham_black.xml", "western_vehicle", xsVectorSet(0.0, 0.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), true));
   setUnit(2, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_brougham_green.xml", "western_vehicle", xsVectorSet(0.0, 0.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), true));
   setUnit(3, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_brougham_wood.xml", "western_vehicle", xsVectorSet(0.0, 0.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), true));
   setUnit(4, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_hansom.xml", "western_vehicle", xsVectorSet(0.0, 0.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), false));
   setUnit(5, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_tram_horse.xml", "western_vehicle", xsVectorSet(0.0, 0.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), true));
   setUnit(6, hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_tram_electric.xml", "western_vehicle", xsVectorSet(0.0, 0.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), false));
   gWires = hcUnitCreateUsingPos(-1, "homecity\\WoL\\Spanish\\madrid_tram_wires.xml", "western_vehicle", xsVectorSet(0.0, 0.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), false);
   int v = 0;
   for (v = 0; < 6)
   {
      setKeeper(v, hcUnitCreateUsingPos(-1, "homecity\\WoL\\western\\western_coachman.xml", "western_vehicle", xsVectorSet(0.0, -50.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), false));
      setRound(v, hcUnitCreateUsingPos(-1, "homecity\\WoL\\western\\western_coachman.xml", "western_vehicle", xsVectorSet(0.0, -50.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), false));
      hcUnitWait(getRound(v), tickOf(v), false);
      play(v, firstOf(v));
   }
   gTicker = hcUnitCreateUsingPos(-1, "homecity\\WoL\\western\\western_coachman.xml", "western_vehicle", xsVectorSet(0.0, -50.0, 0.0), xsVectorSet(0.0, 0.0, 1.0), false);
   hcUnitWait(gTicker, 0.25, false);
}
