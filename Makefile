
.PHONY: build_front build_esp deploy

build_front:
	cd frontend && \
	npm install && \
	npm run build

build_esp:
	cd esp32 && \
	platformio run

deploy: build_front
	cd esp32 && \
	rm -rf data/web && \
	cp -a ../frontend/dist data/web && \
	platformio run --target upload && \
	platformio run --target uploadfs
