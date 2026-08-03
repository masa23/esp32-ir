
.PHONY: build_front build_esp prepare_web deploy

build_front:
	cd frontend && \
	npm install && \
	npm run build

build_esp:
	cd esp32 && \
	platformio run

prepare_web: build_front
	cd esp32 && \
	rm -rf data/web && \
	cp -a ../frontend/dist data/web && \
	find data/web -type f ! -name '*.gz' -exec gzip -9 -n -f {} \;

deploy: prepare_web
	cd esp32 && \
	platformio run --target upload && \
	platformio run --target uploadfs
