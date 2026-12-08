FROM python:3.12-slim

ENV PYTHONDONTWRITEBYTECODE=1 \
    PYTHONUNBUFFERED=1
WORKDIR /app

COPY labs/common/python/obc_protocol.py /app/obc_protocol.py
COPY labs/05-lab/requirements.txt /app/requirements.txt
RUN pip install --no-cache-dir -r /app/requirements.txt
COPY labs/05-lab/receiver/receiver.py /app/receiver.py
COPY labs/05-lab/receiver/replay.jsonl /app/replay.jsonl

ENTRYPOINT ["python", "/app/receiver.py"]
