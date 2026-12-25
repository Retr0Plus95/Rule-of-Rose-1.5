#ifndef _ROR15_TIMED_H
#define _ROR15_TIMED_H
/* Where does a picture that stands still spend its time? A Timed in a function adds up how long it took in this step; a step that took
 * long is written to the log with all of them. Costs nothing without ROR15_LOG. */
namespace ror15
{
struct Timed
{
    explicit Timed(const char *what);
    ~Timed();
    Timed(const Timed &) = delete;
    Timed &operator=(const Timed &) = delete;

private:
    const char        *m_what;
    unsigned long long m_since;
};
void timedStep();       /* once a step */
} // namespace ror15
#endif
