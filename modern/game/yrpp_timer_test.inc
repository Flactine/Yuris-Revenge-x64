// SPDX-License-Identifier: GPL-3.0-or-later
#include "yrpp_timer.hpp"

void CheckYRppTimer() {
    YRpp::TimerStruct timer;
    Verify(timer.Expired(0) && !timer.Completed(0) && !timer.HasStarted(0), "timer default inactive");
    timer.Start(10, 100);
    Verify(timer.GetTimeLeft(103) == 7 && timer.InProgress(103), "timer countdown");
    timer.Pause(103);
    timer.Pause(150);
    Verify(timer.GetTimeLeft(150) == 7 && timer.Expired(150) && timer.HasStarted(150),
           "timer pause retains duration but expires delay");
    timer.Resume(200);
    timer.Resume(201);
    Verify(timer.GetTimeLeft(206) == 1 && timer.Completed(207) && timer.IsTicking(),
           "timer resume and completion");
    timer.Pause(208);
    Verify(!timer.Completed(208) && !timer.HasStarted(208), "timer paused completion inactive");
    timer.Resume(209);
    Verify(timer.Completed(209), "timer resume zero completes");
    timer.Start(5, 210);
    Verify(timer.GetTimeLeft(210) == 5, "timer restart replaces duration");
    timer.Stop();
    Verify(timer.GetTimeLeft(220) == 0 && !timer.Completed(220), "timer stop clears");
    timer.Resume(221);
    Verify(timer.Completed(221), "timer resume after stop ticks zero");
    timer.Start(-3, 230);
    Verify(timer.Completed(230), "timer negative duration completes");
    timer.Start(10, 100);
    Verify(timer.GetTimeLeft(90) == 20, "timer backwards frame behavior");
    timer.Start(2147483647, 2147483647);
    Verify(timer.GetTimeLeft(-2147483647 - 1) == 2147483647, "timer overflow saturates");
    timer.Start(1, 0);
    Verify(timer.Completed(2147483647), "timer distant expiry");
    timer.Start(9, -1);
    Verify(!timer.IsTicking() && timer.GetTimeLeft(0) == 9, "timer source sentinel retained");
}
