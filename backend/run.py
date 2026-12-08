"""Local development only; not a production HTTP server."""
from wsgiref.simple_server import make_server
from app import create_app

if __name__ == '__main__':
    app = create_app()
    def local_app(environ, start_response):
        environ['meshable.local_development'] = True
        return app(environ, start_response)
    with make_server('127.0.0.1', 8000, local_app) as server:
        print('Meshable development portal: http://127.0.0.1:8000', flush=True)
        server.serve_forever()
