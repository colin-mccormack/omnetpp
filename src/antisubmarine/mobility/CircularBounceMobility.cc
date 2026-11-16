#include <cmath>
#include <limits>

#include <omnetpp.h>
#include "inet/mobility/base/MovingMobilityBase.h"

namespace antisubmarine::mobility {

/** Moves at a constant speed and reflects from a circular boundary. */
class CircularBounceMobility : public inet::MovingMobilityBase
{
  private:
    double speed = 0;
    double radius = 0;
    double centerX = 0;
    double centerY = 0;

    /**
     * Advances position along the current velocity vector.
     * @param seconds Elapsed movement duration in seconds.
     * Updates the stored x/y position.
     */
    void moveStraight(double seconds)
    {
        lastPosition.x += lastVelocity.x * seconds;
        lastPosition.y += lastVelocity.y * seconds;
    }

    /**
     * Computes when the current straight path reaches the circular boundary.
     * @return Time to boundary in seconds, or infinity when no hit exists.
     */
    double timeToBoundary() const
    {
        double x = lastPosition.x - centerX;
        double y = lastPosition.y - centerY;
        double vx = lastVelocity.x;
        double vy = lastVelocity.y;
        double a = vx * vx + vy * vy;
        if (a == 0)
            return std::numeric_limits<double>::infinity();

        // Solve |position + velocity * time - center| = radius.
        double b = 2 * (x * vx + y * vy);
        double c = x * x + y * y - radius * radius;
        if (c >= -1e-6 && x * vx + y * vy > 0)
            return 0; // Correct small rounding errors at a boundary start.
        double discriminant = b * b - 4 * a * c;
        if (discriminant < 0)
            return std::numeric_limits<double>::infinity();

        double time = (-b + std::sqrt(discriminant)) / (2 * a);
        return time < 0 ? std::numeric_limits<double>::infinity() : time;
    }

    /**
     * Reflects velocity across the boundary normal at the current position.
     * Snaps position to the boundary and updates velocity direction.
     */
    void reflectFromBoundary()
    {
        double x = lastPosition.x - centerX;
        double y = lastPosition.y - centerY;
        double distance = std::hypot(x, y);
        double normalX = x / distance;
        double normalY = y / distance;
        // Keep future calculations on the exact configured boundary.
        lastPosition.x = centerX + normalX * radius;
        lastPosition.y = centerY + normalY * radius;
        double velocityTowardBoundary = lastVelocity.x * normalX + lastVelocity.y * normalY;
        if (std::abs(velocityTowardBoundary) < 1e-12) {
            // A perfectly tangent straight path would leave the circle, so turn inward.
            lastVelocity.x = -normalX * speed;
            lastVelocity.y = -normalY * speed;
            return;
        }
        lastVelocity.x -= 2 * velocityTowardBoundary * normalX;
        lastVelocity.y -= 2 * velocityTowardBoundary * normalY;
    }

  protected:
    /**
     * Loads movement settings and initializes the seeded heading.
     * @param stage Current OMNeT++ initialization stage.
     * Sets speed, boundary geometry, velocity, and stationary state.
     * @throws cRuntimeError if movement parameters are invalid.
     */
    void initialize(int stage) override
    {
        inet::MovingMobilityBase::initialize(stage);
        if (stage != inet::INITSTAGE_LOCAL)
            return;

        speed = par("speed").doubleValue();
        radius = par("boundaryRadius").doubleValue();
        centerX = par("circleCenterX").doubleValue();
        centerY = par("circleCenterY").doubleValue();
        double heading = inet::deg(par("initialMovementHeading")).get();

        if (!std::isfinite(speed) || speed < 0 || !std::isfinite(radius) || radius <= 0)
            throw omnetpp::cRuntimeError("speed must be nonnegative and boundaryRadius must be positive");
        if (!std::isfinite(centerX) || !std::isfinite(centerY) || !std::isfinite(heading))
            throw omnetpp::cRuntimeError("circle center and movement heading must be finite");

        lastVelocity = inet::Coord(speed * std::cos(heading), speed * std::sin(heading), 0);
        stationary = speed == 0;
    }

    /**
     * Advances movement and reflects at each circular-boundary collision.
     * Updates position and velocity for elapsed simulation time.
     * @throws cRuntimeError if an excessive number of reflections occurs in one update.
     */
    void move() override
    {
        double remaining = (inet::simTime() - lastUpdate).dbl();
        if (remaining <= 0 || speed == 0)
            return;

        int reflections = 0;
        while (remaining > 1e-10) {
            double timeToHit = timeToBoundary();
            if (timeToHit > remaining) {
                moveStraight(remaining);
                break;
            }

            // A zero-time hit means the node is already at the edge and moving out.
            if (timeToHit > 1e-10) {
                moveStraight(timeToHit);
                remaining -= timeToHit;
            }
            reflectFromBoundary();
            if (++reflections > 1000)
                throw omnetpp::cRuntimeError("too many boundary reflections in one mobility update");
        }
        lastUpdate = inet::simTime();
    }

  public:
    /** Creates the mobility module; settings are read during initialization. */
    CircularBounceMobility() = default;
};

} // namespace antisubmarine::mobility

Define_Module(antisubmarine::mobility::CircularBounceMobility);
