.PHONY: doctor compile upload ports monitor test clean

doctor:
	./scripts/doctor.sh

compile:
	./scripts/compile.sh

upload:
	./scripts/upload.sh "$(PORT)"

ports:
	./scripts/list-ports.sh

monitor:
	./scripts/monitor.sh "$(PORT)"

test:
	./scripts/test.sh

clean:
	rm -rf build tests/build
