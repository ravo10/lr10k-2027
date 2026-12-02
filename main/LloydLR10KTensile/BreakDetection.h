/**

    @file      BreakDetection.h
    @brief     Detects the specimen breaking during a test, so the test can end by itself (Settings > Break Detection).
    @details   Portable (no Windows or GUI code) and unit tested (tests/break_detection_test.cpp).

               The old check (CheckForFracture in appstructs.cpp) had these faults:
               - "Manual" and "Automatic" were swapped: the "Manual" button ran the automatic check, and the
                 automatic button ran the manual % check. The settings were also not saved.
               - The automatic check compared two neighbouring frames: a 25 % lower load than in the frame before
                 was a break at once. Worn grips that slip make exactly such a drop, and the load comes back
                 when they grip again, so a slip ended the test. A slow frame (the GUI lagging) made it worse.
               - The highest load was kept from the previous test (a global), and was shared by all tabs.

               Now:
               - Detection starts when the load has been above armLoad (15 N).
               - Manual: a break when the load falls below a share of the highest load (e.g. 20 %).
               - Automatic: a break when the load falls by at least dropFraction of the highest load within
                 suddenMs (a sudden drop), or when it falls below armLoad (all the load is gone).
               - Either way the drop must last confirmMs. If the load rises again during that time (more than
                 recoverFraction of the highest load, at least recoverMinLoad above its lowest value), the grip
                 slipped and caught again: no break, the test goes on (reported as a slip).
               - The break point is the highest point just before the drop (the last point on the curve before
                 it fell), not a point after it.

               Loads are in the test's unit (N or lbf); the caller gives armLoad and recoverMinLoad in that unit.

**/
#pragma once

#include <cmath>
#include <deque>

namespace BreakDetection
{
    enum class Mode { Manual = 0, Automatic = 1 };

    struct Settings
    {
        Mode mode = Mode::Automatic;
        double manualFraction = 0.20;  //!< Manual: a break below this share of the highest load (0..1)
        double dropFraction = 0.40;    //!< Automatic: a drop of this share of the highest load is a break (0..1)
        double confirmMs = 1000.0;     //!< How long the drop must last (ms); longer ignores slipping grips better
        double suddenMs = 500.0;       //!< Automatic: the drop must happen within this time
        double armLoad = 15.0;         //!< Detection starts above this load
        double recoverFraction = 0.05; //!< A rise of this share of the highest load during confirmMs means a slip
        double recoverMinLoad = 3.0;   //!< ... but at least this much (load noise is ~0.8 N)
    };

    struct Point
    {
        double x = 0.0; //!< Extension
        double y = 0.0; //!< Load
    };

    struct Event
    {
        enum class Type { None, Break, Slip };
        Type type = Type::None;
        Point breakPoint;       //!< Break: the last point before the drop
        double dropShare = 0.0; //!< Break/Slip: how much the load fell, as a share of the highest load
    };

    class Detector
    {
    public:
        //! Start a new test.
        void Reset() { *this = Detector(); }

        double MaxLoad() const { return m_maxLoad; }
        bool Armed() const { return m_armed; }
        bool Checking() const { return m_candidate; }

        /**
            @brief  Add a reading (once per frame while the test runs).
            @return Break when the specimen broke (once; then nothing more), Slip when a drop came back.
        **/
        Event Update(double extension, double load, long long nowMs, const Settings& s)
        {
            Event event;
            if (m_broken)
                return event;

            // The recent readings, for the highest load just before a drop
            m_recent.push_back({ nowMs, { extension, load } });
            while (!m_recent.empty() && nowMs - m_recent.front().t > (long long)s.suddenMs)
                m_recent.pop_front();

            if (load > m_maxLoad)
                m_maxLoad = load;
            if (m_maxLoad >= s.armLoad)
                m_armed = true;
            if (!m_armed)
                return event;

            if (!m_candidate)
            {
                // The highest reading within suddenMs (the top of the drop)
                Sample peak = m_recent.front();
                for (const Sample& r : m_recent)
                    if (r.p.y > peak.p.y)
                        peak = r;

                bool dropped = false;
                if (s.mode == Mode::Manual)
                    dropped = load < m_maxLoad * s.manualFraction;
                else
                    dropped = (peak.p.y - load) >= s.dropFraction * m_maxLoad || load < s.armLoad;

                if (dropped)
                {
                    m_candidate = true;
                    m_candidateSinceMs = nowMs;
                    m_breakPoint = peak.p;
                    m_lowestSinceDrop = load;
                }
                return event;
            }

            // Checking a drop: a break only if the load stays down
            if (load < m_lowestSinceDrop)
                m_lowestSinceDrop = load;

            const double recoverBy = std::fmax(s.recoverFraction * m_maxLoad, s.recoverMinLoad);
            if (load > m_lowestSinceDrop + recoverBy)
            {
                // It rose again: the grips slipped and caught again
                event.type = Event::Type::Slip;
                event.dropShare = m_maxLoad > 0.0 ? (m_breakPoint.y - m_lowestSinceDrop) / m_maxLoad : 0.0;
                m_candidate = false;
                return event;
            }

            if (nowMs - m_candidateSinceMs >= (long long)s.confirmMs)
            {
                m_broken = true;
                event.type = Event::Type::Break;
                event.breakPoint = m_breakPoint;
                event.dropShare = m_maxLoad > 0.0 ? (m_breakPoint.y - m_lowestSinceDrop) / m_maxLoad : 0.0;
            }
            return event;
        }

    private:
        struct Sample
        {
            long long t = 0;
            Point p;
        };

        std::deque<Sample> m_recent;
        double m_maxLoad = 0.0;
        bool m_armed = false;
        bool m_candidate = false;
        long long m_candidateSinceMs = 0;
        Point m_breakPoint;
        double m_lowestSinceDrop = 0.0;
        bool m_broken = false;
    };
}
