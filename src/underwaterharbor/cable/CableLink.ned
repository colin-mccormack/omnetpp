package underwaterharbor.cable;

channel CableLink extends ned.DatarateChannel
{
    parameters:
        double length @unit(m);
        double propagationSpeed @unit(mps);
        @class(underwaterharbor::cable::CableLink);
}