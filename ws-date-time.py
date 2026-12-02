import datetime
from spyne import Application, ServiceBase, Integer, Unicode, rcp, String
from spyne.protocol.soap import Soap11
from spyne.server.wsgi import WsgiApplication
import logging
from wsgiref.simple_server import make_server

# Define a date-time class that will be used in the service
class DateTimeService(ServiceBase):

    @rcp(_returns=String)
    def get_current_datetime(ctx):
        current_datetime = datetime.datetime.now()
        return current_datetime.strftime("%Y-%m-%d %H:%M:%S")

# Create a Spyne application
application = Application(
    services=[DateTimeService],
    tns='http://tests.python-zeep.org/',
    in_protocol=Soap11(validator='lxml'),
    out_protocol=Soap11()
)

# Create a WSGI application
wsgi_application = WsgiApplication(application)

# Run the server
if __name__ == '__main__':
    logging.basicConfig(level=logging.ERROR)
    server = make_server('127.0.0.1', 8000, wsgi_application)
    server.serve_forever()